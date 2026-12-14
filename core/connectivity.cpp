#include "core/connectivity.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <numeric>
#include <string>
#include <vector>

namespace eda::core {
namespace {

struct Terminal {
    Point2 position = Point2::Zero();
    ObjectId object;
};

double segment_distance_squared(const Point2& point,
                                const Point2& start,
                                const Point2& end) noexcept {
    const Vector2 segment = end - start;
    const double length_squared = segment.squaredNorm();
    if (length_squared == 0.0) {
        return (point - start).squaredNorm();
    }
    const double t = std::clamp((point - start).dot(segment) / length_squared, 0.0, 1.0);
    return (point - (start + t * segment)).squaredNorm();
}

// 点是否落在线段中段（排除两个端点）。
bool on_segment_interior(const Point2& point, const Point2& first, const Point2& second,
                         double tolerance) noexcept {
    const double tolerance_squared = tolerance * tolerance;
    if ((point - first).squaredNorm() <= tolerance_squared ||
        (point - second).squaredNorm() <= tolerance_squared) {
        return false;
    }
    return segment_distance_squared(point, first, second) <= tolerance_squared;
}

// 两条线段严格相交（交点位于双方中段，且不贴近任一端点）。
bool proper_intersection(const Point2& first_start, const Point2& first_end,
                         const Point2& second_start, const Point2& second_end,
                         double tolerance, Point2& result) noexcept {
    const Vector2 first = first_end - first_start;
    const Vector2 second = second_end - second_start;
    const double denominator = first.x() * second.y() - first.y() * second.x();
    if (std::abs(denominator) <= 1e-12) {
        // 平行或共线：共线重叠不视为连接点。
        return false;
    }
    const Vector2 delta = second_start - first_start;
    const double t = (delta.x() * second.y() - delta.y() * second.x()) / denominator;
    const double u = (delta.x() * first.y() - delta.y() * first.x()) / denominator;
    if (t <= 0.0 || t >= 1.0 || u <= 0.0 || u >= 1.0) {
        return false;
    }

    const Point2 point = first_start + t * first;
    const double tolerance_squared = tolerance * tolerance;
    if ((point - first_start).squaredNorm() <= tolerance_squared ||
        (point - first_end).squaredNorm() <= tolerance_squared ||
        (point - second_start).squaredNorm() <= tolerance_squared ||
        (point - second_end).squaredNorm() <= tolerance_squared) {
        return false;
    }
    result = point;
    return true;
}

class DisjointSet {
public:
    explicit DisjointSet(std::size_t size) : parent_(size), rank_(size, 0) {
        std::iota(parent_.begin(), parent_.end(), std::size_t{0});
    }

    std::size_t find(std::size_t node) {
        while (parent_[node] != node) {
            parent_[node] = parent_[parent_[node]];
            node = parent_[node];
        }
        return node;
    }

    void unite(std::size_t first, std::size_t second) {
        std::size_t a = find(first);
        std::size_t b = find(second);
        if (a == b) {
            return;
        }
        if (rank_[a] < rank_[b]) {
            std::swap(a, b);
        }
        parent_[b] = a;
        if (rank_[a] == rank_[b]) {
            ++rank_[a];
        }
    }

private:
    std::vector<std::size_t> parent_;
    std::vector<int> rank_;
};

struct Accumulator {
    Net net;
    ObjectId min_id;
    bool has_id = false;
};

} // namespace

Netlist derive_netlist(const Document& document, double epsilon) {
    const double tolerance = std::max(0.0, epsilon);
    const double tolerance_squared = tolerance * tolerance;

    std::vector<Terminal> terminals;
    struct WireTerminals {
        ObjectId id;
        std::size_t start = 0;
        std::size_t end = 0;
        Point2 start_position;
        Point2 end_position;
    };
    std::vector<WireTerminals> wires;
    std::vector<std::size_t> junction_terminals;
    std::vector<std::size_t> label_terminals;
    std::vector<std::size_t> port_terminals;
    std::vector<std::size_t> sheet_entry_terminals;
    std::vector<std::size_t> pin_terminals;
    std::vector<std::size_t> bus_entry_terminals;

    terminals.reserve(document.size() * 2);
    for (const auto& [id, object] : document.objects()) {
        if (const Pin* pin = std::get_if<Pin>(&object.entity)) {
            pin_terminals.push_back(terminals.size());
            terminals.push_back(Terminal{pin->position, id});
        } else if (const Wire* wire = std::get_if<Wire>(&object.entity)) {
            const std::size_t start_index = terminals.size();
            terminals.push_back(Terminal{wire->start, id});
            const std::size_t end_index = terminals.size();
            terminals.push_back(Terminal{wire->end, id});
            wires.push_back(WireTerminals{id, start_index, end_index, wire->start, wire->end});
        } else if (const Junction* junction = std::get_if<Junction>(&object.entity)) {
            junction_terminals.push_back(terminals.size());
            terminals.push_back(Terminal{junction->position, id});
        } else if (const NetLabel* label = std::get_if<NetLabel>(&object.entity)) {
            label_terminals.push_back(terminals.size());
            terminals.push_back(Terminal{label->position, id});
        } else if (const Port* port = std::get_if<Port>(&object.entity)) {
            // 端口与网络标签一样作为命名终端参与连通分量；Bus 不短接网络，不参与。
            port_terminals.push_back(terminals.size());
            terminals.push_back(Terminal{port->position, id});
        } else if (const SheetEntry* entry = std::get_if<SheetEntry>(&object.entity)) {
            // 图纸入口是父图纸中的电气连接点，导线可接在其上。
            sheet_entry_terminals.push_back(terminals.size());
            terminals.push_back(Terminal{entry->position, id});
        } else if (const BusEntry* entry = std::get_if<BusEntry>(&object.entity)) {
            // 仅导线侧终点参与连通；总线侧 start 只是几何附着点。
            bus_entry_terminals.push_back(terminals.size());
            terminals.push_back(Terminal{entry->end, id});
        }
    }

    DisjointSet sets(terminals.size());

    // 1. 位置重合（容差内）的端点合并为同一节点。
    for (std::size_t i = 0; i < terminals.size(); ++i) {
        for (std::size_t j = i + 1; j < terminals.size(); ++j) {
            if ((terminals[i].position - terminals[j].position).squaredNorm() <=
                tolerance_squared) {
                sets.unite(i, j);
            }
        }
    }

    // 2. 每条导线连通其两个端点。
    for (const WireTerminals& wire : wires) {
        sets.unite(wire.start, wire.end);
    }

    // 3. 连接点落在导线中段时，把该导线并入连接点所在网络（T 字连接）。
    for (const std::size_t junction_index : junction_terminals) {
        const Point2 position = terminals[junction_index].position;
        for (const WireTerminals& wire : wires) {
            if (segment_distance_squared(position, wire.start_position, wire.end_position) <=
                tolerance_squared) {
                sets.unite(junction_index, wire.start);
            }
        }
    }

    // 总线入口的导线侧终点可落在导线中段，无需额外 Junction；绝不连接其 start。
    for (const std::size_t entry_index : bus_entry_terminals) {
        const Point2 position = terminals[entry_index].position;
        for (const WireTerminals& wire : wires) {
            if (segment_distance_squared(position, wire.start_position, wire.end_position) <=
                tolerance_squared) {
                sets.unite(entry_index, wire.start);
            }
        }
    }

    // 4. 按连通分量汇总网络。
    std::vector<std::size_t> root_of(terminals.size());
    for (std::size_t i = 0; i < terminals.size(); ++i) {
        root_of[i] = sets.find(i);
    }

    std::vector<Accumulator> accumulators;
    std::vector<std::pair<std::size_t, std::size_t>> root_to_accumulator; // root, index
    auto accumulator_for = [&](std::size_t root) -> Accumulator& {
        for (const auto& entry : root_to_accumulator) {
            if (entry.first == root) {
                return accumulators[entry.second];
            }
        }
        root_to_accumulator.emplace_back(root, accumulators.size());
        accumulators.push_back(Accumulator{});
        return accumulators.back();
    };

    auto note_id = [](Accumulator& accumulator, ObjectId id) {
        if (!accumulator.has_id || id.value < accumulator.min_id.value) {
            accumulator.min_id = id;
            accumulator.has_id = true;
        }
    };

    for (const std::size_t index : pin_terminals) {
        Accumulator& accumulator = accumulator_for(root_of[index]);
        const ObjectId pin_id = terminals[index].object;
        accumulator.net.pins.push_back(pin_id);
        note_id(accumulator, pin_id);
        // 电源引脚给它所在的网络提供一个候选名：优先器件 value，缺省用引脚名。
        if (const Object* object = document.find(pin_id)) {
            if (const Pin* pin = std::get_if<Pin>(&object->entity)) {
                if (pin->electrical_type == PinElectricalType::Power) {
                    std::string name;
                    if (const Object* parent = document.find(pin->parent_id)) {
                        if (const Component* component =
                                std::get_if<Component>(&parent->entity)) {
                            name = component->value;
                        }
                    }
                    if (name.empty()) {
                        name = pin->name;
                    }
                    if (!name.empty()) {
                        accumulator.net.power_texts.push_back(std::move(name));
                    }
                }
            }
        }
    }
    for (const WireTerminals& wire : wires) {
        Accumulator& accumulator = accumulator_for(root_of[wire.start]);
        if (std::find(accumulator.net.wires.begin(), accumulator.net.wires.end(), wire.id) ==
            accumulator.net.wires.end()) {
            accumulator.net.wires.push_back(wire.id);
        }
        note_id(accumulator, wire.id);
    }
    for (const std::size_t index : junction_terminals) {
        Accumulator& accumulator = accumulator_for(root_of[index]);
        accumulator.net.junctions.push_back(terminals[index].object);
        note_id(accumulator, terminals[index].object);
    }
    for (const std::size_t index : label_terminals) {
        Accumulator& accumulator = accumulator_for(root_of[index]);
        const ObjectId label_id = terminals[index].object;
        accumulator.net.labels.push_back(label_id);
        if (const Object* object = document.find(label_id)) {
            if (const NetLabel* label = std::get_if<NetLabel>(&object->entity)) {
                accumulator.net.label_texts.push_back(label->text);
            }
        }
        note_id(accumulator, label_id);
    }
    for (const std::size_t index : port_terminals) {
        Accumulator& accumulator = accumulator_for(root_of[index]);
        const ObjectId port_id = terminals[index].object;
        accumulator.net.ports.push_back(port_id);
        if (const Object* object = document.find(port_id)) {
            if (const Port* port = std::get_if<Port>(&object->entity)) {
                accumulator.net.port_texts.push_back(port->name);
            }
        }
        note_id(accumulator, port_id);
    }

    for (const std::size_t index : sheet_entry_terminals) {
        Accumulator& accumulator = accumulator_for(root_of[index]);
        const ObjectId entry_id = terminals[index].object;
        accumulator.net.sheet_entries.push_back(entry_id);
        if (const Object* object = document.find(entry_id)) {
            if (const SheetEntry* entry = std::get_if<SheetEntry>(&object->entity)) {
                accumulator.net.sheet_entry_texts.push_back(entry->name);
            }
        }
        note_id(accumulator, entry_id);
    }

    for (const std::size_t index : bus_entry_terminals) {
        Accumulator& accumulator = accumulator_for(root_of[index]);
        accumulator.net.bus_entries.push_back(terminals[index].object);
        note_id(accumulator, terminals[index].object);
    }

    // 5. 过滤无电气内容的连通分量，并按最小 ObjectId 排序保证确定性。
    std::vector<Accumulator> ordered;
    ordered.reserve(accumulators.size());
    for (Accumulator& accumulator : accumulators) {
        if (accumulator.net.pins.empty() && accumulator.net.wires.empty()) {
            continue;
        }
        ordered.push_back(std::move(accumulator));
    }
    std::sort(ordered.begin(), ordered.end(), [](const Accumulator& lhs, const Accumulator& rhs) {
        return lhs.min_id.value < rhs.min_id.value;
    });

    Netlist netlist;
    std::size_t unnamed = 0;
    for (Accumulator& accumulator : ordered) {
        Net& net = accumulator.net;
        std::sort(net.pins.begin(), net.pins.end());
        std::sort(net.wires.begin(), net.wires.end());
        std::sort(net.junctions.begin(), net.junctions.end());

        if (!net.labels.empty()) {
            std::sort(net.labels.begin(), net.labels.end());
        }
        if (!net.ports.empty()) {
            std::sort(net.ports.begin(), net.ports.end());
        }
        std::sort(net.bus_entries.begin(), net.bus_entries.end());
        // 端口优先于标签命名；取各自 ID 最小者的名字。
        if (!net.ports.empty()) {
            if (const Object* object = document.find(net.ports.front())) {
                if (const Port* port = std::get_if<Port>(&object->entity)) {
                    net.name = port->name;
                }
            }
        }
        if (net.name.empty() && !net.labels.empty()) {
            const Object* object = document.find(net.labels.front());
            if (object != nullptr) {
                if (const NetLabel* label = std::get_if<NetLabel>(&object->entity)) {
                    net.name = label->text;
                }
            }
        }
        // 端口优先于标签命名；取各自 ID 最小者的名字。电源符号名只在不冲突时兜底。
        if (net.name.empty() && !net.power_texts.empty()) {
            std::sort(net.power_texts.begin(), net.power_texts.end());
            net.name = net.power_texts.front();
        }
        // 同一网络上的全部命名文本（标签 + 端口 + 电源名）一起参与冲突检测。
        std::vector<std::string> naming_texts = net.label_texts;
        naming_texts.insert(naming_texts.end(), net.port_texts.begin(), net.port_texts.end());
        naming_texts.insert(naming_texts.end(), net.power_texts.begin(), net.power_texts.end());
        if (!naming_texts.empty()) {
            std::sort(naming_texts.begin(), naming_texts.end());
            naming_texts.erase(std::unique(naming_texts.begin(), naming_texts.end()),
                               naming_texts.end());
            if (naming_texts.size() > 1) {
                std::string detail = "Net '" + net.name + "' has conflicting labels:";
                for (const std::string& text : naming_texts) {
                    detail += " '" + text + "'";
                }
                netlist.label_conflicts.push_back(std::move(detail));
            }
        }
        if (net.name.empty()) {
            net.name = "net_" + std::to_string(++unnamed);
        }
        netlist.nets.push_back(std::move(net));
    }

    // 总线不短接网络。成员区间可来自 Bus.name，也可来自落在线段上的总线标签/端口。
    for (const auto& [id, object] : document.objects()) {
        const Bus* bus = std::get_if<Bus>(&object.entity);
        if (bus == nullptr) {
            continue;
        }
        BusInfo info{id, bus->name, expand_bus_name(bus->name), {}, {}};
        for (const auto& [naming_id, naming_object] : document.objects()) {
            (void)naming_id;
            const Point2* position = nullptr;
            const std::string* text = nullptr;
            if (const NetLabel* label = std::get_if<NetLabel>(&naming_object.entity)) {
                position = &label->position;
                text = &label->text;
            } else if (const Port* port = std::get_if<Port>(&naming_object.entity)) {
                position = &port->position;
                text = &port->name;
            }
            if (position == nullptr ||
                segment_distance_squared(*position, bus->start, bus->end) > tolerance_squared) {
                continue;
            }
            for (std::string member : expand_bus_name(*text)) {
                if (std::find(info.members.begin(), info.members.end(), member) ==
                    info.members.end()) {
                    info.members.push_back(std::move(member));
                }
            }
        }
        netlist.buses.push_back(std::move(info));
    }

    struct EntryBus {
        ObjectId entry;
        std::size_t bus = 0;
    };
    std::vector<EntryBus> associations;
    for (const auto& [entry_id, object] : document.objects()) {
        const BusEntry* entry = std::get_if<BusEntry>(&object.entity);
        if (entry == nullptr) {
            continue;
        }
        std::vector<std::size_t> matching_buses;
        for (std::size_t index = 0; index < netlist.buses.size(); ++index) {
            const Object* bus_object = document.find(netlist.buses[index].id);
            const Bus* bus = bus_object != nullptr ? std::get_if<Bus>(&bus_object->entity) : nullptr;
            if (bus != nullptr && segment_distance_squared(entry->start, bus->start, bus->end) <=
                                      tolerance_squared) {
                matching_buses.push_back(index);
            }
        }
        if (matching_buses.size() != 1) {
            netlist.bus_errors.push_back(
                "Bus entry " + std::to_string(entry_id.value) +
                (matching_buses.empty() ? " does not start on a bus"
                                        : " starts on more than one bus"));
            continue;
        }
        netlist.buses[matching_buses.front()].entries.push_back(entry_id);
        associations.push_back(EntryBus{entry_id, matching_buses.front()});
    }

    std::vector<ObjectId> reported_empty_buses;
    for (const EntryBus& association : associations) {
        BusInfo& bus = netlist.buses[association.bus];
        const std::string bus_name =
            bus.name.empty() ? "Bus " + std::to_string(bus.id.value) : bus.name;
        const Net* connected_net = nullptr;
        for (const Net& net : netlist.nets) {
            if (std::find(net.bus_entries.begin(), net.bus_entries.end(), association.entry) !=
                net.bus_entries.end()) {
                connected_net = &net;
                break;
            }
        }
        if (connected_net == nullptr) {
            netlist.bus_errors.push_back("Bus entry " + std::to_string(association.entry.value) +
                                         " has no electrical net at its wire-side end");
            continue;
        }
        if (bus.members.empty()) {
            if (std::find(reported_empty_buses.begin(), reported_empty_buses.end(), bus.id) ==
                reported_empty_buses.end()) {
                netlist.bus_errors.push_back(bus_name + " has no valid members for its bus entries");
                reported_empty_buses.push_back(bus.id);
            }
            continue;
        }
        if (std::find(bus.members.begin(), bus.members.end(), connected_net->name) ==
            bus.members.end()) {
            netlist.bus_errors.push_back("Bus entry " + std::to_string(association.entry.value) +
                                         " connects net '" + connected_net->name +
                                         "', which is not a member of " + bus_name);
            continue;
        }
        if (std::find(bus.connected_members.begin(), bus.connected_members.end(),
                      connected_net->name) == bus.connected_members.end()) {
            bus.connected_members.push_back(connected_net->name);
        }
    }

    return netlist;
}

std::vector<Point2> plan_junctions(const Document& document, const Point2& start,
                                   const Point2& end, double epsilon, ObjectId ignore) {
    const double tolerance = std::max(0.0, epsilon);
    const double tolerance_squared = tolerance * tolerance;
    const auto near_position = [tolerance_squared](const Point2& first, const Point2& second) {
        return (first - second).squaredNorm() <= tolerance_squared;
    };

    std::vector<Point2> junctions;
    const auto already_occupied = [&](const Point2& point) {
        for (const auto& [id, object] : document.objects()) {
            if (ignore && id == ignore) {
                continue;
            }
            if (const auto* junction = std::get_if<Junction>(&object.entity)) {
                if (near_position(point, junction->position)) {
                    return true;
                }
            } else if (const auto* pin = std::get_if<Pin>(&object.entity)) {
                if (near_position(point, pin->position)) {
                    return true;
                }
            }
        }
        for (const Point2& existing : junctions) {
            if (near_position(point, existing)) {
                return true;
            }
        }
        return false;
    };
    const auto add = [&](const Point2& point) {
        if (!already_occupied(point)) {
            junctions.push_back(point);
        }
    };

    for (const auto& [id, object] : document.objects()) {
        if (ignore && id == ignore) {
            continue;
        }
        const auto* wire = std::get_if<Wire>(&object.entity);
        if (wire == nullptr) {
            continue;
        }

        // T 型：新导线端点落在已有导线中段。
        if (on_segment_interior(start, wire->start, wire->end, tolerance)) {
            add(start);
        }
        if (on_segment_interior(end, wire->start, wire->end, tolerance)) {
            add(end);
        }
        // T 型反接：已有导线端点落在新导线中段。
        if (on_segment_interior(wire->start, start, end, tolerance)) {
            add(wire->start);
        }
        if (on_segment_interior(wire->end, start, end, tolerance)) {
            add(wire->end);
        }

        // X 型：两条导线在中段严格相交。
        Point2 intersection = Point2::Zero();
        if (proper_intersection(start, end, wire->start, wire->end, tolerance, intersection)) {
            add(intersection);
        }
    }
    return junctions;
}

std::vector<std::string> expand_bus_name(std::string_view name) {
    const auto is_space = [](char value) {
        return std::isspace(static_cast<unsigned char>(value)) != 0;
    };
    while (!name.empty() && is_space(name.front())) {
        name.remove_prefix(1);
    }
    while (!name.empty() && is_space(name.back())) {
        name.remove_suffix(1);
    }

    const std::size_t open = name.find('[');
    if (open == std::string_view::npos || open == 0 || name.empty() || name.back() != ']') {
        return {};
    }
    const std::string_view prefix = name.substr(0, open);
    const std::string_view range = name.substr(open + 1, name.size() - open - 2);
    const std::size_t colon = range.find(':');
    if (colon == std::string_view::npos) {
        return {};
    }

    // 索引限最多 4 位十进制数字，避免无意义展开与溢出。
    const auto parse_index = [](std::string_view text, int& result) {
        if (text.empty() || text.size() > 4) {
            return false;
        }
        int value = 0;
        for (const char digit : text) {
            if (digit < '0' || digit > '9') {
                return false;
            }
            value = value * 10 + (digit - '0');
        }
        result = value;
        return true;
    };
    int first = 0;
    int last = 0;
    if (!parse_index(range.substr(0, colon), first) ||
        !parse_index(range.substr(colon + 1), last)) {
        return {};
    }

    constexpr int kMaxMembers = 64;
    const int count = std::abs(first - last) + 1;
    if (count > kMaxMembers) {
        return {};
    }
    std::vector<std::string> members;
    members.reserve(static_cast<std::size_t>(count));
    const int step = first <= last ? 1 : -1;
    for (int index = first;; index += step) {
        members.push_back(std::string(prefix) + std::to_string(index));
        if (index == last) {
            break;
        }
    }
    return members;
}

} // namespace eda::core
