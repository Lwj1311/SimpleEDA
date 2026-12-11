#include "core/erc.h"

#include "core/connectivity.h"

#include <algorithm>
#include <cstdio>
#include <map>

namespace eda::core {
namespace {

constexpr double kConnectionEpsilonMm = 0.01;

std::string pin_display_name(const Document& document, ObjectId pin_id) {
    const Object* object = document.find(pin_id);
    const Pin* pin = object != nullptr ? std::get_if<Pin>(&object->entity) : nullptr;
    if (pin == nullptr) {
        return "?";
    }
    std::string reference = "?";
    if (const Object* parent = document.find(pin->parent_id)) {
        if (const Component* component = std::get_if<Component>(&parent->entity)) {
            if (!component->reference.empty()) {
                reference = component->reference;
            }
        }
    }
    return reference + "." + (pin->number.empty() ? std::string("?") : pin->number);
}

bool is_explicit_driver_pin(PinElectricalType type) noexcept {
    return type == PinElectricalType::Output || type == PinElectricalType::Bidirectional;
}

bool is_input_port(PortDirection direction) noexcept {
    return direction == PortDirection::Input;
}

} // namespace

std::vector<ErcViolation> run_erc(const Document& document) {
    std::vector<ErcViolation> violations;

    std::map<std::string, std::vector<ObjectId>> components_by_reference;
    std::vector<Point2> no_connect_points;
    std::vector<ObjectId> wire_ids;
    for (const auto& [id, object] : document.objects()) {
        if (const Component* component = std::get_if<Component>(&object.entity)) {
            if (component->reference.empty()) {
                char position[64];
                std::snprintf(position, sizeof(position), "%.2f, %.2f", component->position.x(),
                              component->position.y());
                violations.push_back(ErcViolation{
                    ErcSeverity::Warning, "missing_reference",
                    std::string("Component at (") + position + ") has an empty reference", {id}});
            } else {
                components_by_reference[component->reference].push_back(id);
            }
        } else if (const NoConnect* no_connect = std::get_if<NoConnect>(&object.entity)) {
            no_connect_points.push_back(no_connect->position);
        } else if (std::holds_alternative<Wire>(object.entity)) {
            wire_ids.push_back(id);
        }
    }
    for (const auto& [reference, ids] : components_by_reference) {
        if (ids.size() < 2) {
            continue;
        }
        violations.push_back(ErcViolation{
            ErcSeverity::Error, "duplicate_reference",
            "Duplicate reference '" + reference + "' used by " + std::to_string(ids.size()) +
                " components",
            ids});
    }

    const auto has_no_connect = [&no_connect_points](const Point2& position) {
        const double tolerance_squared = kConnectionEpsilonMm * kConnectionEpsilonMm;
        return std::any_of(no_connect_points.begin(), no_connect_points.end(),
                           [&position, tolerance_squared](const Point2& candidate) {
                               return (candidate - position).squaredNorm() <=
                                      tolerance_squared;
                           });
    };

    const Netlist netlist = derive_netlist(document, kConnectionEpsilonMm);
    for (const std::string& conflict : netlist.label_conflicts) {
        violations.push_back(ErcViolation{ErcSeverity::Error, "label_conflict", conflict, {}});
    }
    for (const std::string& error : netlist.bus_errors) {
        violations.push_back(ErcViolation{ErcSeverity::Error, "bus_entry", error, {}});
    }
    for (const Net& net : netlist.nets) {
        // Output 引脚与 Output/Bidirectional 端口都是驱动源；同一网络多个驱动源属于错误。
        std::vector<ObjectId> drivers;
        std::vector<ObjectId> explicit_drivers;
        std::vector<ObjectId> input_terminals;
        std::vector<ObjectId> power_terminals;
        bool has_power_pin = false;
        for (const ObjectId pin_id : net.pins) {
            const Object* object = document.find(pin_id);
            const Pin* pin = object != nullptr ? std::get_if<Pin>(&object->entity) : nullptr;
            if (pin == nullptr) {
                continue;
            }
            if (pin->electrical_type == PinElectricalType::Output) {
                drivers.push_back(pin_id);
            } else if (pin->electrical_type == PinElectricalType::Bidirectional) {
                drivers.push_back(pin_id);
            } else if (pin->electrical_type == PinElectricalType::Power) {
                has_power_pin = true;
                power_terminals.push_back(pin_id);
            } else if (pin->electrical_type == PinElectricalType::Input) {
                input_terminals.push_back(pin_id);
            }
            if (is_explicit_driver_pin(pin->electrical_type)) {
                explicit_drivers.push_back(pin_id);
            }
        }
        for (const ObjectId port_id : net.ports) {
            const Object* object = document.find(port_id);
            const Port* port = object != nullptr ? std::get_if<Port>(&object->entity) : nullptr;
            if (port == nullptr) {
                continue;
            }
            if (port->direction == PortDirection::Output) {
                drivers.push_back(port_id);
                explicit_drivers.push_back(port_id);
            } else if (port->direction == PortDirection::Bidirectional) {
                drivers.push_back(port_id);
                explicit_drivers.push_back(port_id);
            } else if (is_input_port(port->direction)) {
                input_terminals.push_back(port_id);
            }
        }
        if (drivers.size() > 1) {
            std::sort(drivers.begin(), drivers.end());
            violations.push_back(ErcViolation{
                ErcSeverity::Error, "multiple_drivers",
                "Net '" + net.name + "' has " + std::to_string(drivers.size()) +
                    " output drivers",
                std::move(drivers)});
        }

        // 输入终端必须有驱动源，否则信号无法确定电平。
        if (!input_terminals.empty() && drivers.empty()) {
            std::sort(input_terminals.begin(), input_terminals.end());
            violations.push_back(ErcViolation{
                ErcSeverity::Warning, "input_not_driven",
                "Net '" + net.name + "' has input terminals but no driver", input_terminals});
        }

        // 电源网络至少需要一个输出/双向驱动源；单引脚无导线的情况由未连接引脚覆盖。
        if (has_power_pin && explicit_drivers.empty() &&
            !(net.pins.size() == 1 && net.wires.empty())) {
            std::sort(power_terminals.begin(), power_terminals.end());
            violations.push_back(ErcViolation{
                ErcSeverity::Warning, "power_not_driven",
                "Power net '" + net.name + "' has no output driver", power_terminals});
        }

        // 只有一个引脚且没有任何导线的网络：该引脚实际未连接；
        // 若引脚上放了空脚标记（No Connect），则视为有意不连接。
        if (net.pins.size() != 1 || !net.wires.empty()) {
            continue;
        }
        const ObjectId pin_id = net.pins.front();
        const Object* pin_object = document.find(pin_id);
        const Pin* pin = pin_object != nullptr ? std::get_if<Pin>(&pin_object->entity) : nullptr;
        if (pin != nullptr && has_no_connect(pin->position)) {
            continue;
        }
        violations.push_back(ErcViolation{
            ErcSeverity::Warning, "unconnected_pin",
            "Pin " + pin_display_name(document, pin_id) + " is not connected (net '" + net.name +
                "')",
            {pin_id}});
    }

    // 导线端点检查：没有引脚、导线、连接点、标签、端口、总线入口或空脚标记落在两个
    // 端点上时，该导线完全悬空。
    const auto endpoint_connected = [&document](ObjectId wire_id, const Point2& position) {
        const double tolerance_squared = kConnectionEpsilonMm * kConnectionEpsilonMm;
        for (const auto& [id, object] : document.objects()) {
            if (id == wire_id) {
                continue;
            }
            if (const Pin* pin = std::get_if<Pin>(&object.entity)) {
                if ((pin->position - position).squaredNorm() <= tolerance_squared) {
                    return true;
                }
            } else if (const Wire* wire = std::get_if<Wire>(&object.entity)) {
                if (distance_squared(position, wire->start, wire->end) <= tolerance_squared) {
                    return true;
                }
            } else if (const Junction* junction = std::get_if<Junction>(&object.entity)) {
                if ((junction->position - position).squaredNorm() <= tolerance_squared) {
                    return true;
                }
            } else if (const NetLabel* label = std::get_if<NetLabel>(&object.entity)) {
                if ((label->position - position).squaredNorm() <= tolerance_squared) {
                    return true;
                }
            } else if (const Port* port = std::get_if<Port>(&object.entity)) {
                if ((port->position - position).squaredNorm() <= tolerance_squared) {
                    return true;
                }
            } else if (const BusEntry* entry = std::get_if<BusEntry>(&object.entity)) {
                if ((entry->end - position).squaredNorm() <= tolerance_squared) {
                    return true;
                }
            } else if (const NoConnect* no_connect = std::get_if<NoConnect>(&object.entity)) {
                if ((no_connect->position - position).squaredNorm() <= tolerance_squared) {
                    return true;
                }
            }
        }
        return false;
    };
    for (const ObjectId wire_id : wire_ids) {
        const Object* object = document.find(wire_id);
        const Wire* wire = object != nullptr ? std::get_if<Wire>(&object->entity) : nullptr;
        if (wire == nullptr) {
            continue;
        }
        if (!endpoint_connected(wire_id, wire->start) &&
            !endpoint_connected(wire_id, wire->end)) {
            violations.push_back(
                ErcViolation{ErcSeverity::Warning, "dangling_wire",
                             "Wire is not connected to any pin, wire, or label", {wire_id}});
        }
    }

    // 有导线但没有任何引脚、标签、端口或总线入口的网络：无法确定电位。
    for (const Net& net : netlist.nets) {
        if (!net.pins.empty() || net.wires.empty() || !net.labels.empty() ||
            !net.ports.empty() || !net.bus_entries.empty()) {
            continue;
        }
        violations.push_back(ErcViolation{
            ErcSeverity::Warning, "net_without_pin",
            "Net '" + net.name + "' has wiring but no pins", {}});
    }

    std::stable_sort(violations.begin(), violations.end(),
                     [](const ErcViolation& lhs, const ErcViolation& rhs) {
                         if (lhs.severity != rhs.severity) {
                             return lhs.severity == ErcSeverity::Error;
                         }
                         if (lhs.rule != rhs.rule) {
                             return lhs.rule < rhs.rule;
                         }
                         return lhs.message < rhs.message;
                     });
    return violations;
}

} // namespace eda::core
