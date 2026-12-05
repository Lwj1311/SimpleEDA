#include "polyline_draw_action.h"

#include "editor_controller.h"
#include "tool_manager.h"
#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>

void POLYLINE_DRAW_ACTION::on_activate()
{
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
    m_owner.notify_status(QStringLiteral("折线：左键添加顶点，右键/Enter 完成，Esc 取消"));
}

void POLYLINE_DRAW_ACTION::on_deactivate()
{
    m_points.clear();
    QGuiApplication::restoreOverrideCursor();
}

void POLYLINE_DRAW_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                          Qt::MouseButton button, Qt::KeyboardModifiers)
{
    if (button == Qt::RightButton) {
        finish();
        return;
    }
    if (button != Qt::LeftButton) {
        return;
    }
    if (m_points.empty() || !point.isApprox(m_points.back(), 1e-9)) {
        m_points.push_back(point);
    }
    m_current = point;
    m_owner.refresh();
}

void POLYLINE_DRAW_ACTION::on_mouse_move(const QPoint&, const eda::core::Point2& point,
                                         Qt::KeyboardModifiers)
{
    if (m_points.empty()) {
        return;
    }
    m_current = point;
    m_owner.refresh();
}

void POLYLINE_DRAW_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape) {
        m_points.clear();
        m_owner.activate_select();
        event.accept();
    } else if (event.key() == Qt::Key_Return || event.key() == Qt::Key_Enter) {
        finish();
        event.accept();
    }
}

std::vector<PREVIEW_PRIMITIVE> POLYLINE_DRAW_ACTION::preview() const
{
    if (m_points.empty()) {
        return {};
    }
    std::vector<eda::core::Point2> points = m_points;
    if (!m_current.isApprox(points.back(), 1e-9)) {
        points.push_back(m_current);
    }
    eda::core::Style style;
    style.stroke_color = 0xFF0078D4;
    return {{eda::core::Entity{eda::core::Polyline{std::move(points), false}}, style}};
}

void POLYLINE_DRAW_ACTION::finish()
{
    if (m_points.size() >= 2) {
        m_owner.editor().add_polyline(m_points, false);
    }
    m_points.clear();
    m_owner.refresh();
}
