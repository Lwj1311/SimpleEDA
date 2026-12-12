#include "core/commands.h"

#include "core/connectivity.h"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <utility>

namespace eda::core {

namespace {

ChangeSet no_change(const Document& document) {
    return ChangeSet{document.revision(), {}, {}, {}};
}

std::vector<Object> snapshots(const Document& document, const std::vector<ObjectId>& ids) {
    std::vector<Object> result;
    result.reserve(ids.size());
    for (const ObjectId id : ids) {
        if (const Object* object = document.find(id)) {
            result.push_back(*object);
        }
    }
    return result;
}

std::vector<ObjectId> object_ids(const std::vector<Object>& objects) {
    std::vector<ObjectId> ids;
    ids.reserve(objects.size());
    for (const Object& object : objects) {
        ids.push_back(object.id);
    }
    return ids;
}

ChangeSet merge_changes(const Document& document, const std::vector<ChangeSet>& changes) {
    ChangeSet result{document.revision(), {}, {}, {}};
    for (const ChangeSet& change : changes) {
        result.added.insert(result.added.end(), change.added.begin(), change.added.end());
        result.removed.insert(result.removed.end(), change.removed.begin(), change.removed.end());
        result.updated.insert(result.updated.end(), change.updated.begin(), change.updated.end());
    }
    return result;
}

bool near_point(const Point2& first, const Point2& second, double tolerance) {
    return (first - second).squaredNorm() <= tolerance * tolerance;
}

bool point_on_segment_interior(const Point2& point, const Point2& start, const Point2& end,
                               double tolerance) {
    if (near_point(point, start, tolerance) || near_point(point, end, tolerance)) {
        return false;
    }
    const Vector2 segment = end - start;
    const double length_squared = segment.squaredNorm();
    if (length_squared == 0.0) {
        return false;
    }
    const double t = std::clamp((point - start).dot(segment) / length_squared, 0.0, 1.0);
    return (point - (start + t * segment)).squaredNorm() <= tolerance * tolerance;
}

// 指定位置是否仍被电气连接支撑：有引脚、其他导线端点，或两条以上导线交汇。
bool point_supported(const Document& document, const Point2& point,
                     const std::set<ObjectId>& ignored, double tolerance) {
    int crossings = 0;
    for (const auto& [id, object] : document.objects()) {
        if (ignored.contains(id)) {
            continue;
        }
        if (const auto* pin = std::get_if<Pin>(&object.entity)) {
            if (near_point(pin->position, point, tolerance)) {
                return true;
            }
            continue;
        }
        const auto* wire = std::get_if<Wire>(&object.entity);
        if (wire == nullptr) {
            continue;
        }
        if (near_point(wire->start, point, tolerance) ||
            near_point(wire->end, point, tolerance)) {
            return true;
        }
        if (point_on_segment_interior(point, wire->start, wire->end, tolerance)) {
            ++crossings;
        }
    }
    return crossings >= 2;
}

// 旧端点是否仍需要连接点：忽略正在移动的导线本身。
bool wire_endpoint_supported(const Document& document, const Point2& point, ObjectId ignore,
                             double tolerance) {
    return point_supported(document, point, {ignore}, tolerance);
}

// 删除导线后清理孤立的连接点：仅考虑原本落在被删导线上的 Junction；
// 删除后若该点不再被引脚、其他导线端点或至少两条导线交汇支撑，则一并删除。
std::vector<ObjectId> orphaned_junction_ids(const Document& document,
                                            const std::vector<ObjectId>& removed_ids) {
    constexpr double kEpsilon = 0.01;
    const std::set<ObjectId> removed(removed_ids.begin(), removed_ids.end());

    std::vector<const Wire*> removed_wires;
    for (const auto& [id, object] : document.objects()) {
        const auto* wire = std::get_if<Wire>(&object.entity);
        if (wire != nullptr && removed.contains(id)) {
            removed_wires.push_back(wire);
        }
    }
    if (removed_wires.empty()) {
        return {};
    }

    std::vector<ObjectId> result;
    for (const auto& [id, object] : document.objects()) {
        const auto* junction = std::get_if<Junction>(&object.entity);
        if (junction == nullptr || removed.contains(id)) {
            continue;
        }
        const bool on_removed_wire = std::any_of(
            removed_wires.begin(), removed_wires.end(), [&junction, kEpsilon](const Wire* wire) {
                return distance_squared(junction->position, wire->start, wire->end) <=
                       kEpsilon * kEpsilon;
            });
        if (on_removed_wire && !point_supported(document, junction->position, removed, kEpsilon)) {
            result.push_back(id);
        }
    }
    return result;
}

} // namespace

struct CommandHistory::Command {
    enum class Kind {
        Add,
        Delete,
        Move,
        Update,
        Composite,
    };

    Kind kind = Kind::Add;
    std::vector<Object> before;
    std::vector<Object> after;
    // Composite 专用：新增与删除的对象快照；before/after 表示被更新对象的前后快照。
    std::vector<Object> added;
    std::vector<Object> removed;

    ChangeSet undo(Document& document) const {
        switch (kind) {
        case Kind::Add: {
            // 一次 Add 可能写入多个对象（导线 + 自动连接点），必须全部删除。
            std::vector<ObjectId> ids;
            ids.reserve(after.size());
            for (const Object& object : after) {
                ids.push_back(object.id);
            }
            return document.remove(ids);
        }
        case Kind::Delete:
            return document.restore(before);
        case Kind::Move:
        case Kind::Update:
            return document.update(before);
        case Kind::Composite: {
            std::vector<ChangeSet> steps;
            if (!added.empty()) {
                steps.push_back(document.remove(object_ids(added)));
            }
            if (!removed.empty()) {
                steps.push_back(document.restore(removed));
            }
            if (!before.empty()) {
                steps.push_back(document.update(before));
            }
            return merge_changes(document, steps);
        }
        }
        return ChangeSet{document.revision(), {}, {}, {}};
    }

    ChangeSet redo(Document& document) const {
        switch (kind) {
        case Kind::Add:
            return document.restore(after);
        case Kind::Delete: {
            std::vector<ObjectId> ids;
            ids.reserve(before.size());
            for (const Object& object : before) {
                ids.push_back(object.id);
            }
            return document.remove(ids);
        }
        case Kind::Move:
        case Kind::Update:
            return document.update(after);
        case Kind::Composite: {
            std::vector<ChangeSet> steps;
            if (!removed.empty()) {
                steps.push_back(document.remove(object_ids(removed)));
            }
            if (!added.empty()) {
                steps.push_back(document.restore(added));
            }
            if (!after.empty()) {
                steps.push_back(document.update(after));
            }
            return merge_changes(document, steps);
        }
        }
        return ChangeSet{document.revision(), {}, {}, {}};
    }
};

CommandHistory::CommandHistory() = default;
CommandHistory::~CommandHistory() = default;
CommandHistory::CommandHistory(CommandHistory&&) noexcept = default;
CommandHistory& CommandHistory::operator=(CommandHistory&&) noexcept = default;

bool CommandHistory::can_undo() const noexcept {
    return !undo_stack_.empty();
}

bool CommandHistory::can_redo() const noexcept {
    return !redo_stack_.empty();
}

std::size_t CommandHistory::undo_size() const noexcept {
    return undo_stack_.size();
}

std::size_t CommandHistory::redo_size() const noexcept {
    return redo_stack_.size();
}

void CommandHistory::push(std::unique_ptr<Command> command) {
    redo_stack_.clear();
    // 合并事务期间的新增命令只累积快照，结束时统一压入一条复合 Add 命令。
    if (add_group_open_ && command->kind == Command::Kind::Add) {
        add_group_objects_.insert(add_group_objects_.end(), command->after.begin(),
                                  command->after.end());
        return;
    }
    undo_stack_.push_back(std::move(command));
}

void CommandHistory::begin_add_group() {
    if (add_group_open_) {
        return;
    }
    add_group_open_ = true;
    add_group_objects_.clear();
}

void CommandHistory::end_add_group() {
    if (!add_group_open_) {
        return;
    }
    add_group_open_ = false;
    if (add_group_objects_.empty()) {
        return;
    }

    auto command = std::make_unique<Command>();
    command->kind = Command::Kind::Add;
    command->after = std::move(add_group_objects_);
    add_group_objects_.clear();
    redo_stack_.clear();
    undo_stack_.push_back(std::move(command));
}

ChangeSet CommandHistory::add(Document& document, Entity entity, Style style) {
    ChangeSet changes = document.add(std::move(entity), style);
    auto command = std::make_unique<Command>();
    command->kind = Command::Kind::Add;
    command->after = snapshots(document, changes.added);
    push(std::move(command));
    return changes;
}

ChangeSet CommandHistory::add_component(Document& document, Component component,
                                        std::vector<Pin> pins) {
    ChangeSet changes = document.add_component(std::move(component), std::move(pins));
    if (changes.empty()) {
        return changes;
    }

    auto command = std::make_unique<Command>();
    command->kind = Command::Kind::Add;
    command->after = snapshots(document, changes.added);
    push(std::move(command));
    return changes;
}

ChangeSet CommandHistory::add_sheet_symbol(Document& document, SheetSymbol symbol,
                                           std::vector<SheetEntry> entries) {
    ChangeSet changes = document.add_sheet_symbol(std::move(symbol), std::move(entries));
    if (changes.empty()) {
        return changes;
    }

    auto command = std::make_unique<Command>();
    command->kind = Command::Kind::Add;
    command->after = snapshots(document, changes.added);
    push(std::move(command));
    return changes;
}

ChangeSet CommandHistory::sync_sheet_entries(Document& document, ObjectId symbol_id,
                                             std::vector<SheetEntry> entries,
                                             std::vector<ObjectId> remove_ids)
{
    std::vector<ChangeSet> steps;
    std::vector<Object> removed;
    for (const ObjectId id : remove_ids) {
        if (const Object* object = document.find(id)) {
            if (std::get_if<SheetEntry>(&object->entity) != nullptr) {
                removed.push_back(*object);
            }
        }
    }
    if (!removed.empty()) {
        steps.push_back(document.remove(object_ids(removed)));
    }

    std::vector<Object> added;
    for (SheetEntry& entry : entries) {
        // parent_id 统一绑定到目标符号，避免调用方遗漏。
        entry.parent_id = symbol_id;
        if (!is_valid(entry)) {
            throw std::invalid_argument("Cannot sync an invalid sheet entry");
        }
        const ChangeSet change = document.add(Entity{std::move(entry)});
        if (!change.added.empty()) {
            if (const Object* created = document.find(change.added.front())) {
                added.push_back(*created);
            }
        }
        steps.push_back(change);
    }

    if (steps.empty()) {
        return no_change(document);
    }

    auto command = std::make_unique<Command>();
    command->kind = Command::Kind::Composite;
    command->removed = std::move(removed);
    command->added = std::move(added);
    push(std::move(command));
    return merge_changes(document, steps);
}

ChangeSet CommandHistory::add_wire(Document& document, Wire wire, std::vector<Junction> junctions,
                                   Style style) {
    ChangeSet changes = document.add_wire(std::move(wire), std::move(junctions), style);
    if (changes.empty()) {
        return changes;
    }

    auto command = std::make_unique<Command>();
    command->kind = Command::Kind::Add;
    command->after = snapshots(document, changes.added);
    push(std::move(command));
    return changes;
}

ChangeSet CommandHistory::move_wire_endpoint(Document& document, ObjectId id, bool move_start,
                                             const Point2& position) {
    const Object* current = document.find(id);
    if (current == nullptr || current->locked) {
        return no_change(document);
    }
    const auto* original = std::get_if<Wire>(&current->entity);
    if (original == nullptr) {
        return no_change(document);
    }
    if (!is_finite(position)) {
        throw std::invalid_argument("Wire endpoint must be finite");
    }

    constexpr double kEpsilon = 0.01;
    const Point2 old_end = move_start ? original->start : original->end;
    Wire moved = *original;
    if (move_start) {
        moved.start = position;
    } else {
        moved.end = position;
    }
    if (moved == *original || near_point(moved.start, moved.end, kEpsilon)) {
        return no_change(document);
    }

    const Style wire_style = current->style;
    const Object before_wire = *current;
    std::vector<ChangeSet> steps;

    // 1) 先更新导线几何，后续连接点规划基于新几何。
    Object updated = *current;
    updated.entity = Entity{moved};
    steps.push_back(document.update(updated));

    // 2) 旧端点若不再有引脚、其他导线端点或两条以上导线交汇，移除遗留连接点。
    std::vector<Object> removed_junctions;
    for (const auto& [junction_id, candidate] : document.objects()) {
        (void)junction_id;
        const auto* junction = std::get_if<Junction>(&candidate.entity);
        if (junction == nullptr || !near_point(junction->position, old_end, kEpsilon)) {
            continue;
        }
        if (wire_endpoint_supported(document, old_end, id, kEpsilon)) {
            continue;
        }
        removed_junctions.push_back(candidate);
    }
    if (!removed_junctions.empty()) {
        steps.push_back(document.remove(object_ids(removed_junctions)));
    }

    // 3) 新几何与其他导线形成的 T/X 连接需要补连接点。
    std::vector<Object> added_junctions;
    for (const Point2& point : plan_junctions(document, moved.start, moved.end, kEpsilon, id)) {
        const ChangeSet added = document.add(Entity{Junction{point}}, wire_style);
        if (!added.added.empty()) {
            if (const Object* created = document.find(added.added.front())) {
                added_junctions.push_back(*created);
            }
        }
        steps.push_back(added);
    }

    auto command = std::make_unique<Command>();
    command->kind = Command::Kind::Composite;
    command->removed = std::move(removed_junctions);
    command->added = std::move(added_junctions);
    command->before = {before_wire};
    if (const Object* updated_wire = document.find(id)) {
        command->after = {*updated_wire};
    }
    push(std::move(command));

    return merge_changes(document, steps);
}

ChangeSet CommandHistory::transform_component(Document& document, ObjectId id, double rotation,
                                              bool mirrored) {
    // 快照必须覆盖器件及其全部引脚，否则撤销会丢失 Pin 的世界坐标。
    const std::vector<Object> before = snapshots(document, document.expand_with_children({id}));
    ChangeSet changes = document.transform_component(id, rotation, mirrored);
    if (changes.empty()) {
        return changes;
    }

    auto command = std::make_unique<Command>();
    command->kind = Command::Kind::Update;
    command->before = before;
    command->after = snapshots(document, changes.updated);
    push(std::move(command));
    return changes;
}

ChangeSet CommandHistory::remove(Document& document, ObjectId id) {
    return remove(document, std::vector<ObjectId>{id});
}

ChangeSet CommandHistory::remove(Document& document, const std::vector<ObjectId>& ids) {
    // 级联删除的子对象（Component 的 Pin）与因导线删除而孤立的 Junction
    // 必须一并快照，否则撤销会丢失它们。
    const std::vector<ObjectId> expanded_ids = document.expand_with_children(ids);
    std::vector<ObjectId> ordered_ids = expanded_ids;
    for (const ObjectId junction_id : orphaned_junction_ids(document, expanded_ids)) {
        ordered_ids.push_back(junction_id);
    }
    const std::vector<Object> before = snapshots(document, ordered_ids);
    ChangeSet changes = document.remove(ordered_ids);
    if (changes.empty()) {
        return changes;
    }

    auto command = std::make_unique<Command>();
    command->kind = Command::Kind::Delete;
    command->before = before;
    push(std::move(command));
    return changes;
}

ChangeSet CommandHistory::move(Document& document, ObjectId id, const Vector2& delta) {
    return move(document, std::vector<ObjectId>{id}, delta);
}

ChangeSet CommandHistory::move(Document& document,
                               const std::vector<ObjectId>& ids,
                               const Vector2& delta) {
    // 先展开级联影响的对象（Component 的 Pin），确保 before 快照覆盖全部被移动对象。
    const std::vector<ObjectId> ordered_ids = document.expand_with_children(ids);
    const std::vector<Object> original = snapshots(document, ordered_ids);
    ChangeSet changes = document.move(ordered_ids, delta);
    if (changes.empty()) {
        return changes;
    }

    auto command = std::make_unique<Command>();
    command->kind = Command::Kind::Move;
    command->after = snapshots(document, changes.updated);
    command->before.reserve(changes.updated.size());
    for (const ObjectId id : changes.updated) {
        const auto iterator = std::find_if(original.begin(), original.end(), [id](const Object& object) {
            return object.id == id;
        });
        if (iterator != original.end()) {
            command->before.push_back(*iterator);
        }
    }
    push(std::move(command));
    return changes;
}

ChangeSet CommandHistory::update(Document& document, Object object) {
    return update(document, std::vector<Object>{std::move(object)});
}

ChangeSet CommandHistory::update(Document& document, const std::vector<Object>& objects) {
    std::vector<Object> before;
    before.reserve(objects.size());
    for (const Object& object : objects) {
        if (const Object* current = document.find(object.id)) {
            before.push_back(*current);
        }
    }
    ChangeSet changes = document.update(objects);
    if (changes.empty()) {
        return changes;
    }

    auto command = std::make_unique<Command>();
    command->kind = Command::Kind::Update;
    command->before = std::move(before);
    command->after = snapshots(document, changes.updated);
    push(std::move(command));
    return changes;
}

ChangeSet CommandHistory::undo(Document& document) {
    if (undo_stack_.empty()) {
        return no_change(document);
    }

    std::unique_ptr<Command> command = std::move(undo_stack_.back());
    undo_stack_.pop_back();
    ChangeSet changes = command->undo(document);
    redo_stack_.push_back(std::move(command));
    return changes;
}

ChangeSet CommandHistory::redo(Document& document) {
    if (redo_stack_.empty()) {
        return no_change(document);
    }

    std::unique_ptr<Command> command = std::move(redo_stack_.back());
    redo_stack_.pop_back();
    ChangeSet changes = command->redo(document);
    undo_stack_.push_back(std::move(command));
    return changes;
}

void CommandHistory::clear() noexcept {
    undo_stack_.clear();
    redo_stack_.clear();
    add_group_open_ = false;
    add_group_objects_.clear();
}

} // namespace eda::core
