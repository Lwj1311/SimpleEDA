#include "place_component_action.h"

#include "editor_controller.h"
#include "tool_manager.h"
#include <QKeyEvent>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <utility>

namespace {

eda::core::Style ghost_body_style()
{
    eda::core::Style style;
    style.stroke_color = 0xFF2FA8A0;
    style.fill_color = 0x142FA8A0;
    style.line_width = 0.15;
    return style;
}

eda::core::Style ghost_pin_style()
{
    eda::core::Style style;
    style.stroke_color = 0xFFC8A45C;
    style.line_width = 0.1;
    return style;
}

} // namespace

PLACE_COMPONENT_ACTION::PLACE_COMPONENT_ACTION(ToolController& owner, COMPONENT_TEMPLATE templ)
    : BASE_ACTION(owner)
    , m_template(std::move(templ))
{
}

void PLACE_COMPONENT_ACTION::on_activate()
{
    m_following = false;
    m_owner.notify_status(QStringLiteral("放置 %1：左键放置 / R 旋转 / M 镜像 / Esc 取消")
                              .arg(m_template.name));
}

void PLACE_COMPONENT_ACTION::on_deactivate()
{
    m_following = false;
}

void PLACE_COMPONENT_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                            Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (button == Qt::RightButton) {
        exit_placement();
        return;
    }
    if (button != Qt::LeftButton) {
        return;
    }
    m_cursor = point;
    m_free = modifiers.testFlag(Qt::AltModifier);
    m_following = true;
    place();
}

void PLACE_COMPONENT_ACTION::on_mouse_move(const QPoint&, const eda::core::Point2& point,
                                           Qt::KeyboardModifiers modifiers)
{
    m_cursor = point;
    m_free = modifiers.testFlag(Qt::AltModifier);
    m_following = true;
    m_owner.refresh();
}

void PLACE_COMPONENT_ACTION::on_mouse_release(const QPoint&, const eda::core::Point2&,
                                              Qt::MouseButton, Qt::KeyboardModifiers)
{
}

void PLACE_COMPONENT_ACTION::on_key_press(QKeyEvent& event)
{
    switch (event.key()) {
    case Qt::Key_R:
        // 顺时针 90°：quarters 减一（0 → 3 → 2 → 1）。
        m_rotation_quarters = (m_rotation_quarters + 3) % 4;
        m_owner.refresh();
        event.accept();
        break;
    case Qt::Key_M:
        m_mirrored = !m_mirrored;
        m_owner.refresh();
        event.accept();
        break;
    case Qt::Key_Escape:
        exit_placement();
        event.accept();
        break;
    default:
        break;
    }
}

void PLACE_COMPONENT_ACTION::place_at(const eda::core::Point2& world)
{
    m_cursor = world;
    m_free = false;
    m_following = true;
    place();
}

std::vector<PREVIEW_PRIMITIVE> PLACE_COMPONENT_ACTION::preview() const
{
    if (!m_following) {
        return {};
    }

    const eda::core::Component preview_component = ghost();
    std::vector<PREVIEW_PRIMITIVE> result;
    result.push_back({eda::core::Entity{preview_component}, ghost_body_style()});
    for (eda::core::Pin pin : world_pins(preview_component)) {
        result.push_back({eda::core::Entity{std::move(pin)}, ghost_pin_style()});
    }
    return result;
}

eda::core::Point2 PLACE_COMPONENT_ACTION::snapped(const eda::core::Point2& cursor) const
{
    const SNAP_SETTINGS& settings = m_owner.snap_settings();
    if (!settings.snap_enabled || m_free || settings.grid_size_mm <= 0.0) {
        return cursor;
    }
    const double grid = settings.grid_size_mm;
    const auto snap_value = [grid](double value) { return std::round(value / grid) * grid; };

    // 吸附优先级 1：让某个引脚正好落在网格点上（位移不超过吸附半径）。
    double best_distance = settings.pin_radius_ratio * grid;
    eda::core::Point2 best_origin = cursor;
    bool pin_snapped = false;
    for (const eda::core::Pin& local : m_template.pins) {
        const eda::core::Vector2 offset =
            eda::core::transform_local(local.position, rotation_degrees(), m_mirrored);
        const eda::core::Point2 world = cursor + offset;
        const eda::core::Point2 pin_grid(snap_value(world.x()), snap_value(world.y()));
        const eda::core::Point2 origin = pin_grid - offset;
        const double distance = (origin - cursor).norm();
        if (distance <= best_distance) {
            best_distance = distance;
            best_origin = origin;
            pin_snapped = true;
        }
    }
    if (pin_snapped) {
        return best_origin;
    }

    // 吸附优先级 2：器件原点取整到网格。
    return eda::core::Point2(snap_value(cursor.x()), snap_value(cursor.y()));
}

eda::core::Component PLACE_COMPONENT_ACTION::ghost() const
{
    eda::core::Component component = m_template.prototype;
    component.position = snapped(m_cursor);
    component.rotation = rotation_degrees();
    component.mirrored = m_mirrored;
    component.symbol = m_template.symbol_id.toStdString();
    // 单元数与后缀样式属于符号元数据，实例化时必须从模板带入。
    component.section_count = std::max<std::uint32_t>(1, m_template.section_count);
    component.section_suffix = m_template.section_suffix;
    return component;
}

std::vector<eda::core::Pin> PLACE_COMPONENT_ACTION::world_pins(
    const eda::core::Component& component) const
{
    std::vector<eda::core::Pin> result;
    result.reserve(m_template.pins.size());
    for (const eda::core::Pin& local : m_template.pins) {
        eda::core::Pin pin = local;
        pin.parent_id = {};
        pin.position = component.position +
                       eda::core::transform_local(local.position, component.rotation,
                                                  component.mirrored);
        pin.orientation = eda::core::transform_orientation(local.orientation, component.rotation,
                                                           component.mirrored);
        result.push_back(std::move(pin));
    }
    return result;
}

void PLACE_COMPONENT_ACTION::place()
{
    auto& editor = m_owner.editor();
    eda::core::Component component = ghost();
    const std::uint32_t section_count = std::max<std::uint32_t>(1, component.section_count);
    component.section_count = section_count;
    component.section_suffix = m_template.section_suffix;

    if (m_template.power) {
        // 电源符号不进位号/BOM：位号留空，网络名走后端命名链的 value。
        component.reference.clear();
        component.section = 0;
        component.section_count = 1;
    } else {
        const auto& document = editor.document();
        const std::string prefix = m_template.reference_prefix.toStdString();
        const std::string symbol_id = m_template.symbol_id.toStdString();
        const std::optional<eda::core::UnitAssignment> assignment =
            m_target_section ? document.allocate_unit(prefix, symbol_id, *m_target_section,
                                                      section_count)
                             : document.allocate_free_unit(prefix, symbol_id, section_count);
        if (!assignment) {
            m_owner.notify_status(QStringLiteral("单元索引越界：%1 只有 %2 个单元")
                                      .arg(m_template.name)
                                      .arg(section_count));
            return;
        }
        component.reference = assignment->reference;
        component.section = assignment->section;
    }

    const eda::core::ObjectId id = editor.place_component(component, world_pins(component));
    if (!id) {
        return;
    }

    editor.select_only(id);
    m_owner.notify_status(
        QStringLiteral("已放置 %1（连续放置：继续左键点击，Esc 退出）")
            .arg(QString::fromStdString(eda::core::reference_label(component))));
    m_owner.refresh();
}

void PLACE_COMPONENT_ACTION::exit_placement()
{
    // set_current_action 会销毁当前 action，延迟到事件循环再切换，避免自毁。
    ToolController* owner = &m_owner;
    QTimer::singleShot(0, owner, [owner] { owner->activate_select(); });
}
