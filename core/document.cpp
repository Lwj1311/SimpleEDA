#include "core/document.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

namespace eda::core {
namespace {

void validate_object(const Object& object) {
    if (!is_valid(object)) {
        throw std::invalid_argument("Object has an invalid ID, geometry, or style");
    }
}

std::set<ObjectId> sorted_existing_ids(const std::vector<ObjectId>& ids) {
    std::set<ObjectId> result;
    for (const ObjectId id : ids) {
        if (id) {
            result.insert(id);
        }
    }
    return result;
}

const Pin* as_pin(const Object& object) noexcept {
    return std::get_if<Pin>(&object.entity);
}

const SheetEntry* as_sheet_entry(const Object& object) noexcept {
    return std::get_if<SheetEntry>(&object.entity);
}

const std::string* component_reference(const Object& object) noexcept {
    if (const Component* component = std::get_if<Component>(&object.entity);
        component != nullptr && !component->reference.empty()) {
        return &component->reference;
    }
    return nullptr;
}

bool parse_reference_number(std::string_view suffix, std::uint64_t& number) noexcept {
    try {
        number = std::stoull(std::string(suffix));
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

// 子对象的父 id：Pin 归 Component，SheetEntry 归 SheetSymbol；顶层对象返回空。
ObjectId child_parent_id(const Object& object) noexcept {
    if (const Pin* pin = as_pin(object)) {
        return pin->parent_id;
    }
    if (const SheetEntry* entry = as_sheet_entry(object)) {
        return entry->parent_id;
    }
    return ObjectId{};
}

// 由方向向量取最接近的引脚朝向。
PinOrientation orientation_of_direction(const Vector2& direction) noexcept {
    const PinOrientation candidates[] = {
        PinOrientation::Right,
        PinOrientation::Left,
        PinOrientation::Up,
        PinOrientation::Down,
    };
    PinOrientation best = PinOrientation::Right;
    double best_dot = -std::numeric_limits<double>::infinity();
    for (const PinOrientation candidate : candidates) {
        const double dot = direction.dot(orientation_direction(candidate));
        if (dot > best_dot) {
            best_dot = dot;
            best = candidate;
        }
    }
    return best;
}

// 校验子对象的 parent_id 指向一个正确类型的已存在父对象：
// Pin -> Component，SheetEntry -> SheetSymbol。
// lookup 负责在"已加载对象 + 本批对象"中查找父对象。
// 符号模式下 Pin 允许无父对象（独立引脚）；图纸模式仍必须指向 Component。
template <typename Lookup>
void validate_pin_parent(const Object& child_object, DocumentKind kind, const Lookup& lookup) {
    if (const Pin* pin = as_pin(child_object)) {
        if (!pin->parent_id) {
            if (kind == DocumentKind::Symbol) {
                return;
            }
            throw std::invalid_argument("Pin in a schematic must have a parent component");
        }
        const Object* parent = lookup(pin->parent_id);
        if (parent == nullptr) {
            throw std::invalid_argument("Pin references a missing parent component");
        }
        if (std::get_if<Component>(&parent->entity) == nullptr) {
            throw std::invalid_argument("Pin parent must be a component");
        }
        return;
    }
    if (const SheetEntry* entry = as_sheet_entry(child_object)) {
        const Object* parent = lookup(entry->parent_id);
        if (parent == nullptr) {
            throw std::invalid_argument("SheetEntry references a missing parent sheet symbol");
        }
        if (std::get_if<SheetSymbol>(&parent->entity) == nullptr) {
            throw std::invalid_argument("SheetEntry parent must be a sheet symbol");
        }
    }
}

} // namespace

Document::Document(const std::vector<Object>& objects, ObjectId next_id, DocumentKind kind) {
    kind_ = kind;
    if (!next_id) {
        throw std::invalid_argument("next_id must be greater than zero");
    }

    ObjectMap loaded;
    for (const Object& object : objects) {
        validate_object(object);
        if (!loaded.emplace(object.id, object).second) {
            throw std::invalid_argument("Duplicate object ID");
        }
        if (object.id.value >= next_id.value) {
            throw std::invalid_argument("next_id must be greater than every object ID");
        }
    }

    // 校验 Pin 的父对象必须存在且为 Component。
    for (const auto& [id, object] : loaded) {
        (void)id;
        validate_pin_parent(object, kind_, [&loaded](ObjectId parent_id) -> const Object* {
            const auto iterator = loaded.find(parent_id);
            return iterator == loaded.end() ? nullptr : &iterator->second;
        });
    }

    objects_ = std::move(loaded);
    for (const auto& [id, object] : objects_) {
        (void)id;
        index_object(object);
    }
    // 载入后立即按内容去重：多实例同一符号共用一个 section。
    for (auto& [id, object] : objects_) {
        (void)id;
        if (Component* component = std::get_if<Component>(&object.entity);
            component != nullptr && component->section_body != nullptr) {
            component->section_body = symbol_registry_.intern(*component->section_body);
        }
    }
    next_id_ = next_id;
}

const Object* Document::find(ObjectId id) const noexcept {
    const auto iterator = objects_.find(id);
    return iterator == objects_.end() ? nullptr : &iterator->second;
}

void Document::share_symbol_body(Component& component) {
    if (component.section_body != nullptr) {
        component.section_body = symbol_registry_.intern(*component.section_body);
    }
}

void Document::share_symbol_body(Entity& entity) {
    if (Component* component = std::get_if<Component>(&entity); component != nullptr) {
        share_symbol_body(*component);
    }
}



std::vector<ObjectId> Document::children_of(ObjectId id) const {
    const auto iterator = children_.find(id);
    return iterator == children_.end() ? std::vector<ObjectId>{} : iterator->second;
}

void Document::insert_child(ObjectId parent_id, ObjectId child_id) {
    auto& children = children_[parent_id];
    const auto position = std::lower_bound(children.begin(), children.end(), child_id);
    if (position == children.end() || *position != child_id) {
        children.insert(position, child_id);
    }
}

void Document::index_object(const Object& object) {
    if (const std::string* reference = component_reference(object)) {
        index_reference(*reference);
    }

    const ObjectId parent_id = child_parent_id(object);
    if (!parent_id) {
        return;
    }
    parent_of_[object.id] = parent_id;
    insert_child(parent_id, object.id);
}

void Document::unindex_object(const Object& object) {
    if (const std::string* reference = component_reference(object)) {
        unindex_reference(*reference);
    }

    const auto iterator = parent_of_.find(object.id);
    if (iterator == parent_of_.end()) {
        return;
    }
    const auto children_iterator = children_.find(iterator->second);
    if (children_iterator != children_.end()) {
        auto& children = children_iterator->second;
        const auto position = std::lower_bound(children.begin(), children.end(), object.id);
        if (position != children.end() && *position == object.id) {
            children.erase(position);
        }
        if (children.empty()) {
            children_.erase(children_iterator);
        }
    }
    parent_of_.erase(iterator);
}

void Document::index_reference(const std::string& reference) {
    ++reference_counts_[reference];

    // "R12" 同时登记为 (R,12) 和 (R1,2)，与 next_reference 的
    // "前缀 + 纯数字后缀" 语义保持一致。
    std::size_t digit_start = reference.size();
    while (digit_start > 0 &&
           std::isdigit(static_cast<unsigned char>(reference[digit_start - 1])) != 0) {
        --digit_start;
    }
    for (std::size_t split = digit_start; split < reference.size(); ++split) {
        const std::string prefix = reference.substr(0, split);
        std::uint64_t number = 0;
        if (!parse_reference_number(std::string_view(reference).substr(split), number)) {
            continue;
        }
        ++reference_numbers_[prefix][number];
        auto& maximum = reference_max_[prefix];
        maximum = std::max(maximum, number);
    }
}

void Document::unindex_reference(const std::string& reference) {
    const auto count = reference_counts_.find(reference);
    if (count != reference_counts_.end()) {
        if (--count->second == 0) {
            reference_counts_.erase(count);
        }
    }

    std::size_t digit_start = reference.size();
    while (digit_start > 0 &&
           std::isdigit(static_cast<unsigned char>(reference[digit_start - 1])) != 0) {
        --digit_start;
    }
    for (std::size_t split = digit_start; split < reference.size(); ++split) {
        const std::string prefix = reference.substr(0, split);
        std::uint64_t number = 0;
        if (!parse_reference_number(std::string_view(reference).substr(split), number)) {
            continue;
        }
        auto numbers = reference_numbers_.find(prefix);
        if (numbers == reference_numbers_.end()) {
            continue;
        }
        const auto number_count = numbers->second.find(number);
        if (number_count == numbers->second.end()) {
            continue;
        }
        if (--number_count->second == 0) {
            numbers->second.erase(number_count);
        }
        if (numbers->second.empty()) {
            reference_numbers_.erase(numbers);
            reference_max_.erase(prefix);
            continue;
        }
        reference_max_[prefix] = numbers->second.rbegin()->first;
    }
}

std::vector<ObjectId> Document::expand_with_children(const std::vector<ObjectId>& ids) const {
    std::set<ObjectId> targets = sorted_existing_ids(ids);
    const std::vector<ObjectId> seeds(targets.begin(), targets.end());
    for (const ObjectId id : seeds) {
        const Object* object = find(id);
        if (object != nullptr &&
            (std::get_if<Component>(&object->entity) != nullptr ||
             std::get_if<SheetSymbol>(&object->entity) != nullptr)) {
            for (const ObjectId child : children_of(id)) {
                targets.insert(child);
            }
        }
    }
    return std::vector<ObjectId>(targets.begin(), targets.end());
}

ChangeSet Document::no_change() const noexcept {
    return ChangeSet{revision_, {}, {}, {}};
}

ChangeSet Document::add(Entity entity, Style style) {
    share_symbol_body(entity);
    if (!is_valid(entity) || !is_valid(style)) {
        throw std::invalid_argument("Cannot add invalid entity or style");
    }
    if (!next_id_ || next_id_.value == std::numeric_limits<std::uint64_t>::max()) {
        throw std::overflow_error("Object ID space is exhausted");
    }

    const ObjectId id = next_id_;
    Object object{id, std::move(entity), std::move(style), true, false};
    validate_pin_parent(object, kind_, [this](ObjectId parent_id) { return find(parent_id); });
    const auto [iterator, inserted] = objects_.emplace(id, std::move(object));
    if (!inserted) {
        throw std::logic_error("Object ID collision");
    }
    index_object(iterator->second);
    ++next_id_.value;
    return ChangeSet{++revision_, {id}, {}, {}};
}

ChangeSet Document::add_component(Component component, std::vector<Pin> pins) {
    share_symbol_body(component);
    if (!is_valid(component)) {
        throw std::invalid_argument("Cannot add an invalid component");
    }

    const std::uint64_t count = static_cast<std::uint64_t>(pins.size()) + 1;
    const std::uint64_t max_id = std::numeric_limits<std::uint64_t>::max();
    if (!next_id_ || next_id_.value > max_id - count) {
        throw std::overflow_error("Object ID space is exhausted");
    }

    // 先完成全部校验与构建，任何一个 Pin 非法都不落库。
    const ObjectId component_id{next_id_.value};
    std::vector<Object> created;
    created.reserve(pins.size() + 1);
    created.push_back(Object{component_id, Entity{std::move(component)}, Style{}, true, false});

    for (std::size_t index = 0; index < pins.size(); ++index) {
        Pin pin = std::move(pins[index]);
        pin.parent_id = component_id;
        if (!is_valid(pin)) {
            throw std::invalid_argument("Cannot add an invalid pin");
        }
        const ObjectId pin_id{component_id.value + 1 + index};
        created.push_back(Object{pin_id, Entity{std::move(pin)}, Style{}, true, false});
    }

    next_id_.value += count;
    ChangeSet changes{++revision_, {}, {}, {}};
    changes.added.reserve(created.size());
    for (Object& object : created) {
        const ObjectId id = object.id;
        const auto [iterator, inserted] = objects_.emplace(id, std::move(object));
        if (!inserted) {
            throw std::logic_error("Object ID collision");
        }
        index_object(iterator->second);
        changes.added.push_back(id);
    }
    return changes;
}

ChangeSet Document::add_sheet_symbol(SheetSymbol symbol, std::vector<SheetEntry> entries) {
    if (!is_valid(symbol)) {
        throw std::invalid_argument("Cannot add an invalid sheet symbol");
    }

    const std::uint64_t count = static_cast<std::uint64_t>(entries.size()) + 1;
    const std::uint64_t max_id = std::numeric_limits<std::uint64_t>::max();
    if (!next_id_ || next_id_.value > max_id - count) {
        throw std::overflow_error("Object ID space is exhausted");
    }

    // 先完成全部校验与构建，任一 Entry 非法都不落库。
    const ObjectId symbol_id{next_id_.value};
    std::vector<Object> created;
    created.reserve(entries.size() + 1);
    created.push_back(Object{symbol_id, Entity{std::move(symbol)}, Style{}, true, false});

    for (std::size_t index = 0; index < entries.size(); ++index) {
        SheetEntry entry = std::move(entries[index]);
        entry.parent_id = symbol_id;
        if (!is_valid(entry)) {
            throw std::invalid_argument("Cannot add an invalid sheet entry");
        }
        const ObjectId entry_id{symbol_id.value + 1 + index};
        created.push_back(Object{entry_id, Entity{std::move(entry)}, Style{}, true, false});
    }

    next_id_.value += count;
    ChangeSet changes{++revision_, {}, {}, {}};
    changes.added.reserve(created.size());
    for (Object& object : created) {
        const ObjectId id = object.id;
        const auto [iterator, inserted] = objects_.emplace(id, std::move(object));
        if (!inserted) {
            throw std::logic_error("Object ID collision");
        }
        index_object(iterator->second);
        changes.added.push_back(id);
    }
    return changes;
}

ChangeSet Document::add_wire(Wire wire, std::vector<Junction> junctions, Style style) {    if (!is_valid(wire) || !is_valid(style)) {
        throw std::invalid_argument("Cannot add an invalid wire or style");
    }

    const std::uint64_t count = static_cast<std::uint64_t>(junctions.size()) + 1;
    const std::uint64_t max_id = std::numeric_limits<std::uint64_t>::max();
    if (!next_id_ || next_id_.value > max_id - count) {
        throw std::overflow_error("Object ID space is exhausted");
    }

    // 先完成全部校验与构建，任一 Junction 非法都不落库。
    std::vector<Object> created;
    created.reserve(junctions.size() + 1);
    created.push_back(Object{next_id_, Entity{std::move(wire)}, style, true, false});
    for (std::size_t index = 0; index < junctions.size(); ++index) {
        Junction junction = std::move(junctions[index]);
        if (!is_valid(junction)) {
            throw std::invalid_argument("Cannot add an invalid junction");
        }
        created.push_back(Object{ObjectId{next_id_.value + 1 + index},
                                 Entity{std::move(junction)}, style, true, false});
    }

    next_id_.value += count;
    ChangeSet changes{++revision_, {}, {}, {}};
    changes.added.reserve(created.size());
    for (Object& object : created) {
        const ObjectId id = object.id;
        const auto [iterator, inserted] = objects_.emplace(id, std::move(object));
        if (!inserted) {
            throw std::logic_error("Object ID collision");
        }
        index_object(iterator->second);
        changes.added.push_back(id);
    }
    return changes;
}

ChangeSet Document::transform_component(ObjectId id, double rotation, bool mirrored) {
    if (!std::isfinite(rotation)) {
        throw std::invalid_argument("Component rotation must be finite");
    }

    const Object* current = find(id);
    if (current == nullptr) {
        return no_change();
    }
    const Component* component = std::get_if<Component>(&current->entity);
    if (component == nullptr) {
        return no_change();
    }
    if (component->rotation == rotation && component->mirrored == mirrored) {
        return no_change();
    }

    // 先算完全部新状态，任一非法则整体回滚（不落库）。
    std::vector<Object> updated;
    updated.reserve(1 + children_of(id).size());
    Object transformed = *current;
    auto& transformed_component = std::get<Component>(transformed.entity);
    transformed_component.rotation = rotation;
    transformed_component.mirrored = mirrored;
    updated.push_back(std::move(transformed));

    for (const ObjectId child_id : children_of(id)) {
        const Object* child = find(child_id);
        if (child == nullptr) {
            continue;
        }
        const Pin* pin = as_pin(*child);
        if (pin == nullptr) {
            continue;
        }

        const Vector2 local = inverse_transform_local(pin->position - component->position,
                                                      component->rotation,
                                                      component->mirrored);
        const Vector2 local_direction = inverse_transform_local(
            orientation_direction(pin->orientation), component->rotation, component->mirrored);

        Pin moved = *pin;
        moved.position = component->position + transform_local(local, rotation, mirrored);
        moved.orientation =
            orientation_of_direction(transform_local(local_direction, rotation, mirrored));
        if (!is_valid(moved)) {
            throw std::overflow_error("Component transform produced non-finite pin geometry");
        }

        Object copy = *child;
        copy.entity = std::move(moved);
        updated.push_back(std::move(copy));
    }

    ChangeSet changes{++revision_, {}, {}, {}};
    changes.updated.reserve(updated.size());
    for (Object& object : updated) {
        const ObjectId object_id = object.id;
        objects_.at(object_id) = std::move(object);
        changes.updated.push_back(object_id);
    }
    return changes;
}

std::string Document::next_reference(std::string_view prefix) const {
    const auto maximum = reference_max_.find(std::string(prefix));
    std::uint64_t highest = maximum == reference_max_.end() ? 0 : maximum->second;

    std::string candidate;
    do {
        if (highest == std::numeric_limits<std::uint64_t>::max()) {
            throw std::overflow_error("Reference number space is exhausted");
        }
        ++highest;
        candidate = std::string(prefix) + std::to_string(highest);
    } while (reference_counts_.contains(candidate));
    return candidate;
}

std::optional<UnitAssignment> Document::allocate_unit(std::string_view prefix,
                                                     std::string_view symbol_id,
                                                     std::uint32_t section,
                                                     std::uint32_t section_count) const {
    if (section_count == 0 || section >= section_count) {
        return std::nullopt;
    }

    // 收集该 symbol 每个基位号已占用的单元。基位号按出现顺序保留，
    // 让先放置的器件优先扩充单元。
    std::vector<std::string> order;
    std::map<std::string, std::set<std::uint32_t>> used;
    for (const auto& [id, object] : objects_) {
        (void)id;
        const auto* component = std::get_if<Component>(&object.entity);
        if (component == nullptr || component->symbol != symbol_id ||
            component->reference.empty()) {
            continue;
        }
        auto [iterator, inserted] = used.try_emplace(component->reference);
        if (inserted) {
            order.push_back(component->reference);
        }
        iterator->second.insert(component->section);
    }

    for (const std::string& reference : order) {
        if (!used[reference].contains(section)) {
            return UnitAssignment{reference, section};
        }
    }
    return UnitAssignment{next_reference(prefix), section};
}

std::optional<UnitAssignment> Document::allocate_free_unit(std::string_view prefix,
                                                           std::string_view symbol_id,
                                                           std::uint32_t section_count) const {
    if (section_count == 0) {
        return std::nullopt;
    }

    std::vector<std::string> order;
    std::map<std::string, std::set<std::uint32_t>> used;
    for (const auto& [id, object] : objects_) {
        (void)id;
        const auto* component = std::get_if<Component>(&object.entity);
        if (component == nullptr || component->symbol != symbol_id ||
            component->reference.empty()) {
            continue;
        }
        auto [iterator, inserted] = used.try_emplace(component->reference);
        if (inserted) {
            order.push_back(component->reference);
        }
        iterator->second.insert(component->section);
    }

    for (const std::string& reference : order) {
        for (std::uint32_t section = 0; section < section_count; ++section) {
            if (!used[reference].contains(section)) {
                return UnitAssignment{reference, section};
            }
        }
    }
    return UnitAssignment{next_reference(prefix), 0};
}

ChangeSet Document::restore(Object object) {
    return restore(std::vector<Object>{std::move(object)});
}

ChangeSet Document::restore(const std::vector<Object>& objects) {
    if (objects.empty()) {
        return no_change();
    }

    std::set<ObjectId> incoming_ids;
    std::uint64_t highest_id = 0;
    std::map<ObjectId, const Object*> incoming;
    for (const Object& object : objects) {
        validate_object(object);
        if (objects_.contains(object.id) || !incoming_ids.insert(object.id).second) {
            throw std::invalid_argument("Cannot restore a duplicate object ID");
        }
        if (object.id.value == std::numeric_limits<std::uint64_t>::max()) {
            throw std::overflow_error("Restored object ID leaves no usable next_id");
        }
        highest_id = std::max(highest_id, object.id.value);
        incoming.emplace(object.id, &object);
    }

    // Pin 的父对象可以在本批恢复中，也可以已在文档中。
    for (const Object& object : objects) {
        validate_pin_parent(object, kind_, [this, &incoming](ObjectId parent_id) -> const Object* {
            const auto restored = incoming.find(parent_id);
            if (restored != incoming.end()) {
                return restored->second;
            }
            return find(parent_id);
        });
    }

    for (const Object& object : objects) {
        const auto [iterator, inserted] = objects_.emplace(object.id, object);
        if (!inserted) {
            throw std::logic_error("Object ID collision");
        }
        index_object(iterator->second);
    }
    next_id_.value = std::max(next_id_.value, highest_id + 1);

    ChangeSet changes{++revision_, {}, {}, {}};
    changes.added.reserve(incoming_ids.size());
    changes.added.assign(incoming_ids.begin(), incoming_ids.end());
    return changes;
}

ChangeSet Document::remove(ObjectId id) {
    return remove(std::vector<ObjectId>{id});
}

ChangeSet Document::remove(const std::vector<ObjectId>& ids) {
    // 删除 Component 时级联删除其 Pin（Pin 无更深层子对象）。
    const std::vector<ObjectId> targets = expand_with_children(ids);

    std::vector<ObjectId> removed;
    removed.reserve(targets.size());
    for (const ObjectId id : targets) {
        const Object* existing = find(id);
        if (existing != nullptr) {
            unindex_object(*existing);
        }
        if (objects_.erase(id) != 0) {
            removed.push_back(id);
        }
    }

    if (removed.empty()) {
        return no_change();
    }
    return ChangeSet{++revision_, {}, std::move(removed), {}};
}

ChangeSet Document::move(ObjectId id, const Vector2& delta) {
    return move(std::vector<ObjectId>{id}, delta);
}

ChangeSet Document::move(const std::vector<ObjectId>& ids, const Vector2& delta) {
    if (!is_finite(delta)) {
        throw std::invalid_argument("Move delta must be finite");
    }
    if (delta.x() == 0.0 && delta.y() == 0.0) {
        return no_change();
    }

    // 移动 Component 时其 Pin 同步平移。
    const std::vector<ObjectId> targets = expand_with_children(ids);

    std::vector<Object> moved;
    moved.reserve(targets.size());
    for (const ObjectId id : targets) {
        const Object* current = find(id);
        if (current == nullptr) {
            continue;
        }

        Object copy = *current;
        translate(copy.entity, delta);
        if (!is_valid(copy.entity)) {
            throw std::overflow_error("Move produced non-finite geometry");
        }
        if (!(copy.entity == current->entity)) {
            moved.push_back(std::move(copy));
        }
    }

    if (moved.empty()) {
        return no_change();
    }

    ChangeSet changes{++revision_, {}, {}, {}};
    changes.updated.reserve(moved.size());
    for (Object& object : moved) {
        const ObjectId id = object.id;
        objects_.at(id).entity = std::move(object.entity);
        changes.updated.push_back(id);
    }
    return changes;
}

ChangeSet Document::update(Object object) {
    return update(std::vector<Object>{std::move(object)});
}

ChangeSet Document::update(const std::vector<Object>& objects) {
    if (objects.empty()) {
        return no_change();
    }

    ObjectMap requested;
    for (const Object& object : objects) {
        validate_object(object);
        Object shared = object;
        share_symbol_body(shared.entity);
        if (!requested.emplace(shared.id, std::move(shared)).second) {
            throw std::invalid_argument("Duplicate object ID in update");
        }
    }

    for (const auto& [id, object] : requested) {
        (void)id;
        validate_pin_parent(object, kind_, [this, &requested](ObjectId parent_id) -> const Object* {
            const auto pending = requested.find(parent_id);
            if (pending != requested.end()) {
                return &pending->second;
            }
            return find(parent_id);
        });
    }

    std::vector<Object> changed;
    changed.reserve(requested.size());
    for (const auto& [id, object] : requested) {
        const auto current = objects_.find(id);
        if (current != objects_.end() && !(current->second == object)) {
            changed.push_back(object);
        }
    }

    if (changed.empty()) {
        return no_change();
    }

    ChangeSet changes{++revision_, {}, {}, {}};
    changes.updated.reserve(changed.size());
    for (const Object& object : changed) {
        const auto current = objects_.find(object.id);
        unindex_object(current->second);
        objects_.at(object.id) = object;
        index_object(object);
        changes.updated.push_back(object.id);
    }
    return changes;
}

} // namespace eda::core
