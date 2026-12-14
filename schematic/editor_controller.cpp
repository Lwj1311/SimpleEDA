#include "editor_controller.h"

#include "core/annotation.h"
#include "core/connectivity.h"
#include "core/io/schematic_json.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <exception>
#include <filesystem>
#include <set>
#include <utility>

namespace {

std::filesystem::path to_path(const QString& path)
{
#ifdef _WIN32
    return std::filesystem::path(path.toStdWString());
#else
    return std::filesystem::path(path.toUtf8().constData());
#endif
}

void set_error(QString* error, const std::exception& exception)
{
    if (error) {
        *error = QString::fromUtf8(exception.what());
    }
}

eda::core::Style wire_style()
{
    eda::core::Style style;
    style.stroke_color = 0xFF1A7F37;
    style.line_width = 0.2;
    return style;
}

// 位号的非数字前缀（"R12" -> "R"），粘贴时据此分配下一个可用位号。
std::string reference_prefix(const std::string& reference)
{
    std::size_t pos = 0;
    while (pos < reference.size() &&
           std::isdigit(static_cast<unsigned char>(reference[pos])) == 0) {
        ++pos;
    }
    return reference.substr(0, pos);
}

} // namespace

EditorController::EditorController(QObject* parent)
    : QObject(parent)
{
    m_scene.rebuild(m_document);
}

bool EditorController::can_undo() const
{
    return m_history.can_undo();
}

bool EditorController::can_redo() const
{
    return m_history.can_redo();
}

void EditorController::new_file()
{
    m_document = eda::core::Document{};
    m_scene.rebuild(m_document);
    m_selection.clear();
    m_history.clear();
    m_file_path.clear();
    set_dirty(false);
    emit file_changed();
    emit document_changed();
    emit selection_changed();
    emit history_changed();
}

void EditorController::load_from_document(eda::core::Document document)
{
    m_document = std::move(document);
    m_scene.rebuild(m_document);
    m_selection.clear();
    m_history.clear();
    set_dirty(false);
    emit document_changed();
    emit selection_changed();
    emit history_changed();
}

void EditorController::set_file_path(const QString& path)
{
    if (m_file_path == path) {
        return;
    }
    m_file_path = path;
    emit file_changed();
}

void EditorController::set_page(const eda::core::PageSettings& page)
{
    if (m_document.page() == page) {
        return;
    }
    m_document.set_page(page);
    set_dirty(true);
    emit document_changed();
}

bool EditorController::open_file(const QString& path, QString* error)
{
    try {
        auto loaded = eda::core::load_json(to_path(path));
        m_document = std::move(loaded);
        m_scene.rebuild(m_document);
        m_selection.clear();
        m_history.clear();
        m_file_path = path;
        set_dirty(false);
        emit file_changed();
        emit document_changed();
        emit selection_changed();
        emit history_changed();
        return true;
    } catch (const std::exception& exception) {
        set_error(error, exception);
        return false;
    }
}

bool EditorController::save_file(QString* error)
{
    if (m_file_path.isEmpty()) {
        if (error) {
            *error = tr("No file path. Use Save As.");
        }
        return false;
    }
    try {
        eda::core::save_json(m_document, to_path(m_file_path));
        set_dirty(false);
        return true;
    } catch (const std::exception& exception) {
        set_error(error, exception);
        return false;
    }
}

bool EditorController::save_file_as(const QString& path, QString* error)
{
    if (path.isEmpty()) {
        return false;
    }
    try {
        eda::core::save_json(m_document, to_path(path));
        m_file_path = path;
        set_dirty(false);
        emit file_changed();
        return true;
    } catch (const std::exception& exception) {
        set_error(error, exception);
        return false;
    }
}

eda::core::ObjectId EditorController::add_line(const eda::core::Point2& start,
                                               const eda::core::Point2& end)
{
    const auto change = m_history.add(m_document, eda::core::Line{start, end});
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

eda::core::ObjectId EditorController::add_rectangle(const eda::core::Point2& first,
                                                    const eda::core::Point2& second)
{
    const auto rect = eda::core::make_rect(first, second);
    const auto change = m_history.add(
        m_document, eda::core::Rectangle{rect.min(), rect.diagonal()});
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

eda::core::ObjectId EditorController::add_point(const eda::core::Point2& position)
{
    const auto change = m_history.add(m_document, eda::core::Point{position});
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

eda::core::ObjectId EditorController::add_symbol_pin(const eda::core::Pin& pin)
{
    const auto change = m_history.add(m_document, pin);
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

eda::core::ObjectId EditorController::add_net_label(const std::string& text,
                                                    const eda::core::Point2& position)
{
    if (text.empty()) {
        return {};
    }
    eda::core::NetLabel label;
    label.position = position;
    label.text = text;
    const auto change = m_history.add(m_document, label);
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

eda::core::ObjectId EditorController::add_port(const std::string& name,
                                               const eda::core::Point2& position,
                                               eda::core::PortDirection direction)
{
    if (name.empty()) {
        return {};
    }
    eda::core::Port port;
    port.position = position;
    port.name = name;
    port.direction = direction;
    const auto change = m_history.add(m_document, port);
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

eda::core::ObjectId EditorController::add_sheet_symbol(
    const eda::core::SheetSymbol& symbol, const std::vector<eda::core::SheetEntry>& entries)
{
    if (symbol.sheet_id == 0) {
        return {};
    }
    for (const auto& entry : entries) {
        if (entry.name.empty()) {
            return {};
        }
    }
    const auto change = m_history.add_sheet_symbol(m_document, symbol, entries);
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

void EditorController::sync_sheet_entries(eda::core::ObjectId symbol_id,
                                          const std::vector<eda::core::SheetEntry>& entries,
                                          const std::vector<eda::core::ObjectId>& remove_ids)
{
    if (!symbol_id) {
        return;
    }
    const auto change = m_history.sync_sheet_entries(m_document, symbol_id, entries, remove_ids);
    publish_change(change);
}

eda::core::ObjectId EditorController::add_text(const std::string& text,
                                               const eda::core::Point2& position, double height)
{
    if (text.empty()) {
        return {};
    }
    eda::core::Text entity;
    entity.position = position;
    entity.text = text;
    entity.height = height;
    const auto change = m_history.add(m_document, entity);
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

eda::core::ObjectId EditorController::add_bus(const eda::core::Point2& start,
                                              const eda::core::Point2& end,
                                              const std::string& name)
{
    if (start.isApprox(end, 1e-9)) {
        return {};
    }
    eda::core::Bus bus;
    bus.start = start;
    bus.end = end;
    bus.name = name;
    eda::core::Style style;
    style.stroke_color = 0xFF8E44AD;
    style.line_width = 0.6;
    const auto change = m_history.add(m_document, bus, style);
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

eda::core::ObjectId EditorController::add_bus_entry(const eda::core::Point2& start,
                                                    const eda::core::Point2& end)
{
    if (start.isApprox(end, 1e-9)) {
        return {};
    }
    eda::core::Style style;
    style.stroke_color = 0xFF8E44AD;
    style.line_width = 0.25;
    const auto change = m_history.add(m_document, eda::core::BusEntry{start, end}, style);
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

eda::core::ObjectId EditorController::add_no_connect(const eda::core::Point2& position)
{
    eda::core::Style style;
    style.stroke_color = 0xFFD32F2F;
    style.line_width = 0.25;
    const auto change = m_history.add(m_document, eda::core::NoConnect{position}, style);
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

eda::core::ObjectId EditorController::add_circle(const eda::core::Point2& center, double radius)
{    const auto change = m_history.add(m_document, eda::core::Circle{center, radius});
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

eda::core::ObjectId EditorController::add_arc(const eda::core::Point2& center, double radius,
                                              double start_angle, double end_angle)
{
    const auto change =
        m_history.add(m_document, eda::core::Arc{center, radius, start_angle, end_angle});
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

eda::core::ObjectId EditorController::add_polyline(std::vector<eda::core::Point2> points,
                                                   bool closed)
{
    const auto change =
        m_history.add(m_document, eda::core::Polyline{std::move(points), closed});
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

eda::core::ObjectId EditorController::add_spline(std::vector<eda::core::Point2> points)
{
    const auto change = m_history.add(m_document, eda::core::Spline{std::move(points)});
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

eda::core::ObjectId EditorController::add_wire(const eda::core::Point2& start,
                                               const eda::core::Point2& end)
{
    const auto points = eda::core::plan_junctions(m_document, start, end);
    std::vector<eda::core::Junction> junctions;
    junctions.reserve(points.size());
    for (const auto& point : points) {
        junctions.push_back(eda::core::Junction{point});
    }
    const auto change = m_history.add_wire(m_document, eda::core::Wire{start, end}, junctions,
                                           wire_style());
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

void EditorController::begin_wire_group()
{
    m_history.begin_add_group();
}

void EditorController::end_wire_group()
{
    m_history.end_add_group();
    // 合并期间未向撤销栈压入命令，这里补发一次历史变化以刷新撤销按钮状态。
    emit history_changed();
}

void EditorController::move_wire_endpoint(eda::core::ObjectId id, bool move_start,
                                          const eda::core::Point2& position)
{
    const auto change = m_history.move_wire_endpoint(m_document, id, move_start, position);
    if (!change.empty()) {
        publish_change(change);
    }
}

eda::core::ObjectId EditorController::place_component(const eda::core::Component& component,
                                                      const std::vector<eda::core::Pin>& pins)
{
    const auto change = m_history.add_component(m_document, component, pins);
    publish_change(change);
    return change.added.empty() ? eda::core::ObjectId{} : change.added.front();
}

void EditorController::transform_component(eda::core::ObjectId id, double rotation, bool mirrored)
{
    const auto* object = m_document.find(id);
    if (!object || object->locked) {
        return;
    }
    publish_change(m_history.transform_component(m_document, id, rotation, mirrored));
}

void EditorController::rotate_selected_component(int quarter_turns)
{
    if (quarter_turns == 0) {
        return;
    }
    const eda::core::ObjectId target = selected_component_id();
    if (!target) {
        return;
    }
    const auto* object = m_document.find(target);
    if (!object || object->locked) {
        return;
    }
    const auto* component = std::get_if<eda::core::Component>(&object->entity);
    if (!component) {
        return;
    }
    double rotation = std::fmod(component->rotation + 90.0 * quarter_turns, 360.0);
    if (rotation < 0.0) {
        rotation += 360.0;
    }
    transform_component(target, rotation, component->mirrored);
}

void EditorController::mirror_selected_component(bool horizontal)
{
    const eda::core::ObjectId target = selected_component_id();
    if (!target) {
        return;
    }
    const auto* object = m_document.find(target);
    if (!object || object->locked) {
        return;
    }
    const auto* component = std::get_if<eda::core::Component>(&object->entity);
    if (!component) {
        return;
    }

    // 垂直翻转在器件局部坐标中等价于水平镜像后再旋转 180°。
    double rotation = component->rotation;
    if (!horizontal) {
        rotation = std::fmod(rotation + 180.0, 360.0);
    }
    transform_component(target, rotation, !component->mirrored);
}

eda::core::ObjectId EditorController::selected_component_id() const
{
    for (const auto id : m_selection.ids()) {
        const auto* object = m_document.find(id);
        if (!object || object->locked) {
            continue;
        }
        if (std::get_if<eda::core::Component>(&object->entity)) {
            return id;
        }
        if (const auto* pin = std::get_if<eda::core::Pin>(&object->entity)) {
            return pin->parent_id;
        }
    }
    return {};
}

void EditorController::update_object(const eda::core::Object& object)
{
    apply_object_update(object, false);
}

void EditorController::set_object_visible(eda::core::ObjectId id, bool visible)
{
    const auto* current = m_document.find(id);
    if (!current || current->visible == visible) {
        return;
    }
    eda::core::Object updated = *current;
    updated.visible = visible;
    apply_object_update(updated, true);
}

void EditorController::set_object_locked(eda::core::ObjectId id, bool locked)
{
    const auto* current = m_document.find(id);
    if (!current || current->locked == locked) {
        return;
    }
    eda::core::Object updated = *current;
    updated.locked = locked;
    apply_object_update(updated, true);
}

void EditorController::show_all_objects()
{
    std::vector<eda::core::Object> updates;
    for (const auto& [id, object] : m_document.objects()) {
        (void)id;
        if (!object.visible) {
            eda::core::Object shown = object;
            shown.visible = true;
            updates.push_back(std::move(shown));
        }
    }
    if (updates.empty()) {
        return;
    }
    publish_change(m_history.update(m_document, updates));
}

void EditorController::apply_object_update(const eda::core::Object& object, bool allow_locked)
{
    const auto* current = m_document.find(object.id);
    if (!current || (current->locked && !allow_locked)) {
        return;
    }

    eda::core::Object updated = object;
    std::vector<eda::core::Object> objects;
    objects.push_back(updated);

    // 引脚的锁定状态必须跟随所属器件；可见性允许单独开关。
    if (const auto* pin = std::get_if<eda::core::Pin>(&updated.entity)) {
        if (const auto* parent = m_document.find(pin->parent_id)) {
            updated.locked = parent->locked;
            objects.front() = updated;
        }
    }

    // 器件锁定状态变化时同步全部引脚，仍作为一步撤销。
    if (std::holds_alternative<eda::core::Component>(updated.entity)) {
        for (const auto id : m_document.children_of(updated.id)) {
            const auto* child = m_document.find(id);
            if (!child || !std::holds_alternative<eda::core::Pin>(child->entity)) {
                continue;
            }
            if (child->locked == updated.locked) {
                continue;
            }
            eda::core::Object pin = *child;
            pin.locked = updated.locked;
            objects.push_back(std::move(pin));
        }
    }

    publish_change(m_history.update(m_document, objects));
}

void EditorController::delete_selection()
{
    std::vector<eda::core::ObjectId> ids;
    for (const auto id : m_selection.ids()) {
        const auto* object = m_document.find(id);
        if (object && !object->locked) {
            ids.push_back(id);
        }
    }
    publish_change(m_history.remove(m_document, ids));
}

void EditorController::move_selected(const eda::core::Vector2& delta)
{
    if (delta.isZero(0.0)) {
        return;
    }
    std::vector<eda::core::ObjectId> ids;
    for (const auto id : m_selection.ids()) {
        const auto* object = m_document.find(id);
        if (!object || object->locked) {
            continue;
        }
        // Pin 不允许独立拖动：重定向为拖动其所属 Component，避免产生游离 Pin。
        if (const auto* pin = std::get_if<eda::core::Pin>(&object->entity)) {
            const auto* parent = m_document.find(pin->parent_id);
            if (parent && !parent->locked) {
                ids.push_back(pin->parent_id);
            }
        } else {
            ids.push_back(id);
        }
    }
    publish_change(m_history.move(m_document, ids, delta));
}

void EditorController::undo()
{
    if (m_history.can_undo()) {
        publish_change(m_history.undo(m_document));
    }
}

std::vector<eda::core::ObjectId> EditorController::selected_top_level_ids() const
{
    std::set<eda::core::ObjectId> ids;
    for (const auto id : m_selection.ids()) {
        const auto* object = m_document.find(id);
        if (!object || object->locked) {
            continue;
        }
        // Pin / 图纸入口不允许独立复制/对齐：重定向为其所属父对象。
        eda::core::ObjectId parent_id{};
        if (const auto* pin = std::get_if<eda::core::Pin>(&object->entity)) {
            parent_id = pin->parent_id;
        } else if (const auto* entry = std::get_if<eda::core::SheetEntry>(&object->entity)) {
            parent_id = entry->parent_id;
        }
        if (parent_id) {
            const auto* parent = m_document.find(parent_id);
            if (parent && !parent->locked) {
                ids.insert(parent_id);
            }
        } else {
            ids.insert(id);
        }
    }
    return {ids.begin(), ids.end()};
}

void EditorController::copy_selection()
{
    const auto ids = selected_top_level_ids();
    if (ids.empty()) {
        return;
    }
    m_clipboard.clear();
    for (const auto id : ids) {
        const auto* object = m_document.find(id);
        m_clipboard.push_back(*object);
        // 子对象随父对象一起复制：器件带引脚，图纸符号带图纸入口。
        if (std::holds_alternative<eda::core::Component>(object->entity) ||
            std::holds_alternative<eda::core::SheetSymbol>(object->entity)) {
            for (const auto child : m_document.children_of(id)) {
                m_clipboard.push_back(*m_document.find(child));
            }
        }
    }
    m_paste_offset = eda::core::Vector2::Zero();
    emit clipboard_changed();
}

void EditorController::cut_selection()
{
    if (selected_top_level_ids().empty()) {
        return;
    }
    copy_selection();
    delete_selection();
}

void EditorController::paste_clipboard()
{
    if (m_clipboard.empty()) {
        return;
    }
    // 每次粘贴相对上一份副本偏移两个默认网格，避免与原对象完全重叠。
    constexpr double step_mm = 2.54;
    m_paste_offset += eda::core::Vector2(step_mm, -step_mm);
    const eda::core::Vector2 delta = m_paste_offset;

    std::vector<eda::core::ObjectId> added;
    eda::core::ChangeSet merged{m_document.revision(), {}, {}, {}};
    const auto append_change = [&merged](const eda::core::ChangeSet& change) {
        merged.added.insert(merged.added.end(), change.added.begin(), change.added.end());
        merged.removed.insert(merged.removed.end(), change.removed.begin(), change.removed.end());
        merged.updated.insert(merged.updated.end(), change.updated.begin(), change.updated.end());
    };
    m_history.begin_add_group();
    for (const auto& object : m_clipboard) {
        if (std::get_if<eda::core::Pin>(&object.entity)) {
            continue; // Pin 随所属 Component 一起重建。
        }
        if (std::get_if<eda::core::SheetEntry>(&object.entity)) {
            continue; // 图纸入口随所属 SheetSymbol 一起重建。
        }
        if (const auto* component = std::get_if<eda::core::Component>(&object.entity)) {
            eda::core::Component copy = *component;
            copy.position += delta;
            if (!copy.reference.empty()) {
                copy.reference = m_document.next_reference(reference_prefix(copy.reference));
            }
            std::vector<eda::core::Pin> pins;
            for (const auto& candidate : m_clipboard) {
                if (const auto* pin = std::get_if<eda::core::Pin>(&candidate.entity);
                    pin && pin->parent_id == object.id) {
                    eda::core::Pin copy_pin = *pin;
                    copy_pin.position += delta;
                    pins.push_back(std::move(copy_pin));
                }
            }
            const auto change = m_history.add_component(m_document, copy, pins);
            if (!change.added.empty()) {
                added.push_back(change.added.front());
            }
            append_change(change);
        } else if (const auto* symbol =
                       std::get_if<eda::core::SheetSymbol>(&object.entity)) {
            // 图纸符号连同其入口一起重建，入口 parent_id 由 add_sheet_symbol 重新绑定。
            eda::core::SheetSymbol copy = *symbol;
            copy.position += delta;
            std::vector<eda::core::SheetEntry> entries;
            for (const auto& candidate : m_clipboard) {
                if (const auto* entry = std::get_if<eda::core::SheetEntry>(&candidate.entity);
                    entry && entry->parent_id == object.id) {
                    eda::core::SheetEntry copy_entry = *entry;
                    copy_entry.position += delta;
                    entries.push_back(std::move(copy_entry));
                }
            }
            const auto change = m_history.add_sheet_symbol(m_document, copy, entries);
            if (!change.added.empty()) {
                added.push_back(change.added.front());
            }
            append_change(change);
        } else {
            const auto change = m_history.add(
                m_document, eda::core::translated(object.entity, delta), object.style);
            if (!change.added.empty()) {
                added.push_back(change.added.front());
            }
            append_change(change);
        }
    }
    m_history.end_add_group();
    // 整次粘贴只做一次场景索引更新与一次重绘。
    publish_change(merged);
    // 粘贴完成后选中全部新增顶层对象。
    m_selection.clear();
    for (const auto id : added) {
        m_selection.add(id);
    }
    emit selection_changed();
    emit history_changed();
}

void EditorController::duplicate_selection()
{
    if (selected_top_level_ids().empty()) {
        return;
    }
    copy_selection();
    paste_clipboard();
}

void EditorController::align_selected(AlignMode mode)
{
    const auto ids = selected_top_level_ids();
    if (ids.size() < 2) {
        return;
    }

    eda::core::Rect2 group;
    std::vector<std::pair<eda::core::ObjectId, eda::core::Rect2>> items;
    items.reserve(ids.size());
    for (const auto id : ids) {
        const auto* object = m_document.find(id);
        const eda::core::Rect2 item_bounds = eda::core::bounds(*object);
        if (item_bounds.isEmpty()) {
            continue;
        }
        group.extend(item_bounds);
        items.emplace_back(id, item_bounds);
    }
    if (items.size() < 2) {
        return;
    }

    std::vector<eda::core::Object> updates;
    for (const auto& [id, item_bounds] : items) {
        eda::core::Vector2 delta = eda::core::Vector2::Zero();
        switch (mode) {
        case AlignMode::Left:
            delta.x() = group.min().x() - item_bounds.min().x();
            break;
        case AlignMode::HorizontalCenter:
            delta.x() = group.center().x() - item_bounds.center().x();
            break;
        case AlignMode::Right:
            delta.x() = group.max().x() - item_bounds.max().x();
            break;
        case AlignMode::Top:
            delta.y() = group.max().y() - item_bounds.max().y();
            break;
        case AlignMode::VerticalCenter:
            delta.y() = group.center().y() - item_bounds.center().y();
            break;
        case AlignMode::Bottom:
            delta.y() = group.min().y() - item_bounds.min().y();
            break;
        }
        if (delta.isZero(0.0)) {
            continue;
        }
        const auto* object = m_document.find(id);
        eda::core::Object copy = *object;
        copy.entity = eda::core::translated(object->entity, delta);
        updates.push_back(std::move(copy));
        // 器件引脚存世界坐标，必须随本体一起平移。
        if (std::holds_alternative<eda::core::Component>(object->entity)) {
            for (const auto child : m_document.children_of(id)) {
                eda::core::Object pin = *m_document.find(child);
                pin.entity = eda::core::translated(pin.entity, delta);
                updates.push_back(std::move(pin));
            }
        }
    }
    publish_change(m_history.update(m_document, updates));
}

void EditorController::bring_selected_to_front()
{
    change_z_order(ZOrderOperation::BringToFront);
}

void EditorController::send_selected_to_back()
{
    change_z_order(ZOrderOperation::SendToBack);
}

void EditorController::raise_selected()
{
    change_z_order(ZOrderOperation::Raise);
}

void EditorController::lower_selected()
{
    change_z_order(ZOrderOperation::Lower);
}

void EditorController::annotate_references()
{
    const std::vector<eda::core::Object> updated = eda::core::plan_reference_annotation(m_document);
    if (updated.empty()) {
        return;
    }
    const auto change = m_history.update(m_document, updated);
    publish_change(change);
}

void EditorController::change_z_order(ZOrderOperation operation)
{
    std::set<eda::core::ObjectId> selected;
    for (const auto id : m_document.expand_with_children(selected_top_level_ids())) {
        const auto* object = m_document.find(id);
        if (object != nullptr && !object->locked) {
            selected.insert(id);
        }
    }
    if (selected.empty()) {
        return;
    }

    std::vector<eda::core::ObjectId> ordered;
    ordered.reserve(m_document.size());
    for (const auto& [id, object] : m_document.objects()) {
        (void)object;
        ordered.push_back(id);
    }
    if (ordered.size() < 2) {
        return;
    }
    std::sort(ordered.begin(), ordered.end(), [this](eda::core::ObjectId first,
                                                      eda::core::ObjectId second) {
        return eda::core::z_order_less(*m_document.find(first), *m_document.find(second));
    });
    const auto original = ordered;
    const auto is_selected = [&selected](eda::core::ObjectId id) {
        return selected.find(id) != selected.end();
    };

    switch (operation) {
    case ZOrderOperation::BringToFront:
        std::stable_partition(ordered.begin(), ordered.end(), [&](eda::core::ObjectId id) {
            return !is_selected(id);
        });
        break;
    case ZOrderOperation::SendToBack:
        std::stable_partition(ordered.begin(), ordered.end(), is_selected);
        break;
    case ZOrderOperation::Raise:
        // 从顶层向下扫描，连续选中项作为一组向上移动且不改变内部顺序。
        for (std::size_t index = ordered.size() - 1; index > 0; --index) {
            const std::size_t current = index - 1;
            if (is_selected(ordered[current]) && !is_selected(ordered[current + 1])) {
                std::swap(ordered[current], ordered[current + 1]);
            }
        }
        break;
    case ZOrderOperation::Lower:
        for (std::size_t index = 1; index < ordered.size(); ++index) {
            if (is_selected(ordered[index]) && !is_selected(ordered[index - 1])) {
                std::swap(ordered[index], ordered[index - 1]);
            }
        }
        break;
    }
    if (ordered == original) {
        return;
    }

    // 压缩为 [-N+1, 0] 的确定层级。顶层保持 0，使之后新增的同层级对象按 ID 位于最上方。
    const auto count = static_cast<std::int64_t>(ordered.size());
    std::vector<eda::core::Object> updates;
    updates.reserve(ordered.size());
    for (std::size_t index = 0; index < ordered.size(); ++index) {
        eda::core::Object updated = *m_document.find(ordered[index]);
        updated.z_order = static_cast<std::int64_t>(index) - (count - 1);
        if (updated.z_order != m_document.find(ordered[index])->z_order) {
            updates.push_back(std::move(updated));
        }
    }
    publish_change(m_history.update(m_document, updates));
}

void EditorController::redo()
{
    if (m_history.can_redo()) {
        publish_change(m_history.redo(m_document));
    }
}

eda::core::ObjectId EditorController::hit_test(const eda::core::Point2& point) const
{
    constexpr double tolerance_mm = 0.5;
    auto candidates = m_scene.query_point(point, tolerance_mm);
    std::sort(candidates.begin(), candidates.end(), [this](eda::core::ObjectId first,
                                                           eda::core::ObjectId second) {
        return eda::core::z_order_less(*m_document.find(first), *m_document.find(second));
    });
    const auto matches = [&](eda::core::ObjectId id, bool want_pin) {
        const auto* object = m_document.find(id);
        if (!object || !object->visible || !type_allowed(*object)) {
            return false;
        }
        if ((eda::core::type_of(*object) == eda::core::ObjectType::Pin) != want_pin) {
            return false;
        }
        return eda::core::hit_test(*object, point, tolerance_mm);
    };

    // 引脚是布线吸附目标，必须优先于器件本体被选中。
    for (auto it = candidates.rbegin(); it != candidates.rend(); ++it) {
        if (matches(*it, true)) {
            return *it;
        }
    }
    for (auto it = candidates.rbegin(); it != candidates.rend(); ++it) {
        if (matches(*it, false)) {
            return *it;
        }
    }
    return {};
}

bool EditorController::is_selected(eda::core::ObjectId id) const
{
    return m_selection.contains(id);
}

std::vector<eda::core::ObjectId> EditorController::selected_ids() const
{
    return m_selection.ids();
}

void EditorController::select_only(eda::core::ObjectId id)
{
    const auto previous = m_selection.ids();
    m_selection.clear();
    const auto* object = m_document.find(id);
    if (object && object->visible && type_allowed(*object)) {
        m_selection.add(id);
    }
    if (previous != m_selection.ids()) {
        emit selection_changed();
    }
}

void EditorController::toggle_selection(eda::core::ObjectId id)
{
    const auto previous = m_selection.ids();
    if (m_selection.contains(id)) {
        m_selection.remove(id);
    } else {
        const auto* object = m_document.find(id);
        if (object && object->visible && type_allowed(*object)) {
            m_selection.add(id);
        }
    }
    if (previous != m_selection.ids()) {
        emit selection_changed();
    }
}

void EditorController::select_rectangle(const eda::core::Point2& first,
                                        const eda::core::Point2& second, bool additive)
{
    const auto previous = m_selection.ids();
    if (!additive) {
        m_selection.clear();
    }
    const auto rect = eda::core::make_rect(first, second);
    std::vector<eda::core::ObjectId> hits;
    for (const auto id : m_scene.query(rect)) {
        const auto* object = m_document.find(id);
        if (object && object->visible && type_allowed(*object) &&
            eda::core::intersects(*object, rect)) {
            hits.push_back(id);
        }
    }
    // 框选命中器件时连同其 Pin 一起选中，避免半选状态。
    for (const auto id : m_document.expand_with_children(hits)) {
        const auto* object = m_document.find(id);
        if (object && object->visible && type_allowed(*object)) {
            m_selection.add(id);
        }
    }
    if (previous != m_selection.ids()) {
        emit selection_changed();
    }
}

void EditorController::select_all()
{
    const auto previous = m_selection.ids();
    m_selection.clear();
    std::vector<eda::core::ObjectId> ids;
    ids.reserve(m_document.size());
    for (const auto& [id, object] : m_document.objects()) {
        (void)object;
        ids.push_back(id);
    }
    for (const auto id : m_document.expand_with_children(ids)) {
        const auto* object = m_document.find(id);
        if (object && object->visible && type_allowed(*object)) {
            m_selection.add(id);
        }
    }
    if (previous != m_selection.ids()) {
        emit selection_changed();
    }
}

void EditorController::clear_selection()
{
    if (!m_selection.empty()) {
        m_selection.clear();
        emit selection_changed();
    }
}

void EditorController::set_filter(const SELECTION_MASK& filter)
{
    m_filter = filter;
    const auto previous = m_selection.ids();
    for (const auto id : previous) {
        const auto* object = m_document.find(id);
        if (!object || !type_allowed(*object)) {
            m_selection.remove(id);
        }
    }
    if (previous != m_selection.ids()) {
        emit selection_changed();
    }
}

void EditorController::publish_change(const eda::core::ChangeSet& change, bool modifies_document)
{
    if (change.empty()) {
        return;
    }
    m_scene.apply_change(m_document, change);
    m_selection.prune(m_document);
    for (const auto id : std::vector<eda::core::ObjectId>(m_selection.ids())) {
        const auto* object = m_document.find(id);
        if (!object || !type_allowed(*object)) {
            m_selection.remove(id);
        }
    }
    if (modifies_document) {
        set_dirty(true);
    }
    emit document_changed();
    emit selection_changed();
    emit history_changed();
}

void EditorController::set_dirty(bool dirty)
{
    if (m_dirty != dirty) {
        m_dirty = dirty;
        emit dirty_changed();
    }
}

bool EditorController::type_allowed(const eda::core::Object& object) const
{
    switch (eda::core::type_of(object)) {
    case eda::core::ObjectType::Line:
        return m_filter.line;
    case eda::core::ObjectType::Rectangle:
        return m_filter.rectangle;
    case eda::core::ObjectType::Point:
        return m_filter.point;
    case eda::core::ObjectType::Circle:
        return m_filter.circle;
    case eda::core::ObjectType::Arc:
        return m_filter.arc;
    case eda::core::ObjectType::Polyline:
        return m_filter.polyline;
    case eda::core::ObjectType::Spline:
        return m_filter.spline;
    case eda::core::ObjectType::Component:
        return m_filter.component;
    case eda::core::ObjectType::Pin:
        return m_filter.pin;
    case eda::core::ObjectType::Wire:
        return m_filter.wire;
    case eda::core::ObjectType::Junction:
        return m_filter.junction;
    case eda::core::ObjectType::NetLabel:
        return m_filter.net_label;
    case eda::core::ObjectType::Port:
        return m_filter.port;
    case eda::core::ObjectType::SheetSymbol:
        return m_filter.sheet_symbol;
    case eda::core::ObjectType::SheetEntry:
        return m_filter.sheet_entry;
    case eda::core::ObjectType::Bus:
        return m_filter.bus;
    case eda::core::ObjectType::BusEntry:
        return m_filter.bus_entry;
    case eda::core::ObjectType::NoConnect:
        return m_filter.no_connect;
    case eda::core::ObjectType::Text:
        return m_filter.text;
    }
    return false;
}
