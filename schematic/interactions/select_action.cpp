#include "select_action.h"

#include "editor_controller.h"
#include "snap.h"
#include "tool_manager.h"
#include <QGuiApplication>
#include <QKeyEvent>
#include <QStyleHints>

void SELECT_ACTION::on_mouse_press(const QPoint& screen, const eda::core::Point2& point,
                                   Qt::MouseButton button, Qt::KeyboardModifiers)
{
    if (button != Qt::LeftButton) {
        return;
    }
    m_start_screen = screen;
    m_start = point;
    m_current = point;
    m_hit = m_owner.editor().hit_test(point);

    // 导线端点优先于整体拖动：命中端点时进入端点拖拽。
    if (const auto endpoint = find_wire_endpoint(point)) {
        auto& editor = m_owner.editor();
        if (!editor.is_selected(endpoint->id)) {
            editor.select_only(endpoint->id);
        }
        m_wire_id = endpoint->id;
        m_moving_start = endpoint->move_start;
        m_fixed_endpoint = endpoint->grabbed;
        m_other_endpoint = endpoint->other;
        m_wire_drag_active = false;
        m_mode = Mode::DraggingWireEndpoint;
        m_owner.refresh();
        return;
    }

    m_mode = m_hit ? Mode::Pressed : Mode::BoxSelecting;
}

void SELECT_ACTION::on_mouse_move(const QPoint& screen, const eda::core::Point2& point,
                                  Qt::KeyboardModifiers modifiers)
{
    m_current = point;
    auto& editor = m_owner.editor();
    if (m_mode == Mode::DraggingWireEndpoint) {
        if (!m_wire_drag_active && dragged_far_enough(screen)) {
            m_wire_drag_active = true;
        }
        if (m_wire_drag_active) {
            m_current = wire_snap::resolve(editor.document(), point, m_fixed_endpoint,
                                           m_owner.snap_settings(),
                                           modifiers.testFlag(Qt::AltModifier),
                                           m_owner.orthogonal_mode() ||
                                               modifiers.testFlag(Qt::ShiftModifier),
                                           true, m_wire_id);
            m_owner.refresh();
        }
        return;
    }
    if (m_mode == Mode::Pressed && dragged_far_enough(screen)) {
        if (!editor.is_selected(m_hit)) {
            if (modifiers & Qt::ControlModifier) {
                editor.toggle_selection(m_hit);
            } else {
                editor.select_only(m_hit);
            }
        }
        // 拖动位移取整到网格整数倍，拖动开始时不会产生跳变。
        m_mode = Mode::Dragging;
    }
    if (m_mode == Mode::Dragging) {
        m_current = snapped_move_point(point, modifiers.testFlag(Qt::AltModifier));
    }
    if (m_mode == Mode::Dragging || m_mode == Mode::BoxSelecting) {
        m_owner.refresh();
    }
}

void SELECT_ACTION::on_mouse_release(const QPoint& screen, const eda::core::Point2& point,
                                     Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (button != Qt::LeftButton) {
        return;
    }
    auto& editor = m_owner.editor();
    const bool additive = modifiers.testFlag(Qt::ControlModifier);
    switch (m_mode) {
    case Mode::Pressed:
        if (additive) {
            editor.toggle_selection(m_hit);
        } else {
            editor.select_only(m_hit);
        }
        break;
    case Mode::Dragging:
        // 与拖动预览保持一致：使用吸附后的坐标作为最终位移。
        m_current = snapped_move_point(point, modifiers.testFlag(Qt::AltModifier));
        editor.move_selected(m_current - m_start);
        break;
    case Mode::DraggingWireEndpoint:
        if (m_wire_drag_active) {
            const eda::core::Point2 target =
                wire_snap::resolve(editor.document(), point, m_fixed_endpoint,
                                   m_owner.snap_settings(),
                                   modifiers.testFlag(Qt::AltModifier),
                                   m_owner.orthogonal_mode() ||
                                       modifiers.testFlag(Qt::ShiftModifier),
                                   true, m_wire_id);
            // 避免拖成零长度导线。
            if (!target.isApprox(m_fixed_endpoint, 1e-9) &&
                !target.isApprox(m_other_endpoint, 1e-9)) {
                editor.move_wire_endpoint(m_wire_id, m_moving_start, target);
            }
        }
        break;
    case Mode::BoxSelecting:
        if (dragged_far_enough(screen)) {
            editor.select_rectangle(m_start, point, additive);
        } else if (!additive) {
            editor.clear_selection();
        }
        break;
    case Mode::Idle:
        break;
    }
    reset_interaction();
    m_owner.refresh();
}

void SELECT_ACTION::on_key_press(QKeyEvent& event)
{
    auto& editor = m_owner.editor();
    if (event.key() == Qt::Key_Escape) {
        if (m_mode == Mode::Idle) {
            editor.clear_selection();
        } else {
            reset_interaction();
        }
        m_owner.refresh();
        event.accept();
    } else if (event.key() == Qt::Key_Delete || event.key() == Qt::Key_Backspace) {
        editor.delete_selection();
        event.accept();
    } else if (event.key() == Qt::Key_A && event.modifiers().testFlag(Qt::ControlModifier)) {
        editor.select_all();
        event.accept();
    } else if (event.key() == Qt::Key_Left || event.key() == Qt::Key_Right ||
               event.key() == Qt::Key_Up || event.key() == Qt::Key_Down) {
        // 方向键平移选中对象：默认 1 个网格，按住 Shift 精调到 0.1 个网格。
        const double grid = m_owner.snap_settings().grid_size_mm;
        const double step = event.modifiers().testFlag(Qt::ShiftModifier) ? grid / 10.0 : grid;
        eda::core::Vector2 delta = eda::core::Vector2::Zero();
        switch (event.key()) {
        case Qt::Key_Left:
            delta.x() = -step;
            break;
        case Qt::Key_Right:
            delta.x() = step;
            break;
        case Qt::Key_Up:
            delta.y() = step;
            break;
        case Qt::Key_Down:
            delta.y() = -step;
            break;
        default:
            break;
        }
        editor.move_selected(delta);
        event.accept();
    }
}

std::vector<eda::core::ObjectId> SELECT_ACTION::move_target_ids() const
{
    std::vector<eda::core::ObjectId> ids;
    const auto& editor = m_owner.editor();
    for (const auto id : editor.selected_ids()) {
        const auto* object = editor.document().find(id);
        if (!object || object->locked) {
            continue;
        }
        if (const auto* pin = std::get_if<eda::core::Pin>(&object->entity)) {
            ids.push_back(pin->parent_id);
        } else {
            ids.push_back(id);
        }
    }

    std::vector<eda::core::ObjectId> result;
    for (const auto id : editor.document().expand_with_children(ids)) {
        const auto* object = editor.document().find(id);
        if (object && !object->locked) {
            result.push_back(id);
        }
    }
    return result;
}

eda::core::Point2 SELECT_ACTION::snapped_move_point(const eda::core::Point2& point,
                                                    bool free) const
{
    const SNAP_SETTINGS& settings = m_owner.snap_settings();
    if (free || !settings.snap_enabled || settings.grid_size_mm <= 0.0) {
        return point;
    }
    // 只对位移取整：保持对象间相对位置，且不与光标产生初始偏移。
    const eda::core::Point2 delta = wire_snap::grid_point(point - m_start, settings.grid_size_mm);
    return m_start + delta;
}

std::vector<PREVIEW_PRIMITIVE> SELECT_ACTION::preview() const
{
    eda::core::Style style;
    style.stroke_color = 0xFF0078D4;
    style.line_width = 0.1;
    if (m_mode == Mode::BoxSelecting) {
        const auto rect = eda::core::make_rect(m_start, m_current);
        return {{eda::core::Rectangle{rect.min(), rect.diagonal()}, style}};
    }
    if (m_mode == Mode::DraggingWireEndpoint) {
        if (!m_wire_drag_active) {
            return {};
        }
        return {{eda::core::Entity{eda::core::Wire{m_fixed_endpoint, m_current}}, style}};
    }
    if (m_mode != Mode::Dragging) {
        return {};
    }

    std::vector<PREVIEW_PRIMITIVE> result;
    const auto delta = m_current - m_start;
    const auto& editor = m_owner.editor();
    for (const auto id : move_target_ids()) {
        const auto* object = editor.document().find(id);
        if (object) {
            result.push_back({eda::core::translated(object->entity, delta), object->style});
        }
    }
    return result;
}

std::vector<eda::core::ObjectId> SELECT_ACTION::hidden_ids() const
{
    if (m_mode == Mode::Dragging) {
        return move_target_ids();
    }
    if (m_mode == Mode::DraggingWireEndpoint && m_wire_drag_active && m_wire_id) {
        return {m_wire_id};
    }
    return {};
}

std::optional<SELECT_ACTION::WireEndpointHit> SELECT_ACTION::find_wire_endpoint(
    const eda::core::Point2& point) const
{
    constexpr double kGrabRadius = 0.8;
    const auto& editor = m_owner.editor();
    const auto& document = editor.document();
    const auto try_wire = [&point, kGrabRadius](const eda::core::Object& object,
                                                std::optional<WireEndpointHit>& best,
                                                double& best_distance) {
        const auto* wire = std::get_if<eda::core::Wire>(&object.entity);
        if (wire == nullptr) {
            return;
        }
        const double start_distance = (wire->start - point).norm();
        if (start_distance <= best_distance) {
            best_distance = start_distance;
            best = WireEndpointHit{object.id, true, wire->start, wire->end};
        }
        const double end_distance = (wire->end - point).norm();
        if (end_distance <= best_distance) {
            best_distance = end_distance;
            best = WireEndpointHit{object.id, false, wire->end, wire->start};
        }
    };

    // 优先当前选中的导线，避免共享端点处误拖其他导线。
    std::optional<WireEndpointHit> best;
    double best_distance = kGrabRadius;
    for (const eda::core::ObjectId id : editor.selected_ids()) {
        if (const eda::core::Object* object = document.find(id)) {
            if (!object->locked) {
                try_wire(*object, best, best_distance);
            }
        }
    }
    if (best) {
        return best;
    }

    for (const auto& [id, object] : document.objects()) {
        (void)id;
        if (!object.locked) {
            try_wire(object, best, best_distance);
        }
    }
    return best;
}

bool SELECT_ACTION::dragged_far_enough(const QPoint& screen) const
{
    return (screen - m_start_screen).manhattanLength() >=
           QGuiApplication::styleHints()->startDragDistance();
}

void SELECT_ACTION::reset_interaction()
{
    m_mode = Mode::Idle;
    m_hit = {};
    m_wire_id = {};
    m_moving_start = false;
    m_wire_drag_active = false;
}
