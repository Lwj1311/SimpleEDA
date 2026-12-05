#include "arc_draw_action.h"

#include "editor_controller.h"
#include "snap.h"
#include "tool_manager.h"
#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>
#include <cmath>
#include <numbers>

namespace {

double angle_degrees(const eda::core::Point2& center, const eda::core::Point2& point)
{
    return std::atan2(point.y() - center.y(), point.x() - center.x()) * 180.0 /
           std::numbers::pi;
}

// 逆时针扫角，保证结果在 (0, 360]。
double ccw_sweep(double start, double end)
{
    double sweep = end - start;
    while (sweep <= 0.0) {
        sweep += 360.0;
    }
    return sweep;
}

} // namespace

void ARC_DRAW_ACTION::on_activate()
{
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
}

void ARC_DRAW_ACTION::on_deactivate()
{
    reset_state();
    QGuiApplication::restoreOverrideCursor();
}

void ARC_DRAW_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                     Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (button == Qt::RightButton) {
        reset_state();
        m_owner.refresh();
        return;
    }
    if (button != Qt::LeftButton) {
        return;
    }

    const eda::core::Point2 target = wire_snap::resolve_cursor(
        m_owner.editor().document(), point, m_owner.snap_settings(),
        modifiers.testFlag(Qt::AltModifier));

    if (!m_center) {
        m_center = target;
        m_current = target;
    } else if (!m_start_angle) {
        const double radius = (target - *m_center).norm();
        if (radius <= 1e-6) {
            reset_state();
            m_owner.refresh();
            return;
        }
        m_radius = radius;
        m_start_angle = angle_degrees(*m_center, target);
        m_current = target;
    } else {
        const double start = *m_start_angle;
        const double end = start + ccw_sweep(start, angle_degrees(*m_center, target));
        if (m_radius > 1e-6) {
            m_owner.editor().add_arc(*m_center, m_radius, start, end);
        }
        reset_state();
    }
    m_owner.refresh();
}

void ARC_DRAW_ACTION::on_mouse_move(const QPoint&, const eda::core::Point2& point,
                                    Qt::KeyboardModifiers modifiers)
{
    if (m_center) {
        m_current = wire_snap::resolve_cursor(m_owner.editor().document(), point,
                                              m_owner.snap_settings(),
                                              modifiers.testFlag(Qt::AltModifier));
        m_owner.refresh();
    }
}

void ARC_DRAW_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape) {
        reset_state();
        m_owner.activate_select();
        event.accept();
    }
}

std::vector<PREVIEW_PRIMITIVE> ARC_DRAW_ACTION::preview() const
{
    eda::core::Style style;
    style.stroke_color = 0xFF0078D4;
    if (!m_center) {
        return {};
    }
    if (!m_start_angle) {
        return {{eda::core::Entity{eda::core::Point{*m_center}}, style}};
    }
    const double start = *m_start_angle;
    const double end = start + ccw_sweep(start, angle_degrees(*m_center, m_current));
    return {{eda::core::Entity{eda::core::Arc{*m_center, m_radius, start, end}}, style}};
}

void ARC_DRAW_ACTION::reset_state()
{
    m_center.reset();
    m_start_angle.reset();
    m_radius = 0.0;
}
