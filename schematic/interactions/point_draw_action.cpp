#include "point_draw_action.h"

#include "editor_controller.h"
#include "tool_manager.h"
#include <QGuiApplication>
#include <QCursor>
#include <QKeyEvent>

void POINT_DRAW_ACTION::on_activate()
{
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
}

void POINT_DRAW_ACTION::on_deactivate()
{
    QGuiApplication::restoreOverrideCursor();
}

void POINT_DRAW_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                       Qt::MouseButton button, Qt::KeyboardModifiers)
{
    if (button == Qt::LeftButton) {
        m_owner.editor().add_point(point);
        m_owner.notify_status(QString("Point: %1, %2 mm").arg(point.x()).arg(point.y()));
    }
}

void POINT_DRAW_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape) {
        m_owner.activate_select();
        event.accept();
    }
}
