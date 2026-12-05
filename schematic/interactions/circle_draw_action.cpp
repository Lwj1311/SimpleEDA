#include "circle_draw_action.h"

#include "editor_controller.h"
#include "tool_manager.h"
#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>

void CIRCLE_DRAW_ACTION::on_activate()
{
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
}

void CIRCLE_DRAW_ACTION::on_deactivate()
{
    m_center.reset();
    QGuiApplication::restoreOverrideCursor();
}

void CIRCLE_DRAW_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                        Qt::MouseButton button, Qt::KeyboardModifiers)
{
    if (button == Qt::RightButton) {
        m_center.reset();
        m_owner.refresh();
        return;
    }
    if (button != Qt::LeftButton) {
        return;
    }
    if (!m_center) {
        m_center = point;
        m_current = point;
    } else {
        const double radius = (point - *m_center).norm();
        if (radius > 1e-6) {
            m_owner.editor().add_circle(*m_center, radius);
        }
        m_center.reset();
    }
    m_owner.refresh();
}

void CIRCLE_DRAW_ACTION::on_mouse_move(const QPoint&, const eda::core::Point2& point,
                                       Qt::KeyboardModifiers)
{
    if (m_center) {
        m_current = point;
        m_owner.refresh();
    }
}

void CIRCLE_DRAW_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape) {
        m_center.reset();
        m_owner.activate_select();
        event.accept();
    }
}

std::vector<PREVIEW_PRIMITIVE> CIRCLE_DRAW_ACTION::preview() const
{
    if (!m_center) {
        return {};
    }
    eda::core::Style style;
    style.stroke_color = 0xFF0078D4;
    return {{eda::core::Entity{eda::core::Circle{*m_center,
                                                  (m_current - *m_center).norm()}},
             style}};
}
