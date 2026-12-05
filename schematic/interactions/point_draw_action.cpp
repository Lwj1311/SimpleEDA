#include "point_draw_action.h"

#include "editor_controller.h"
#include "snap.h"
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
                                       Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (button == Qt::LeftButton) {
        const eda::core::Point2 target = wire_snap::resolve_cursor(
            m_owner.editor().document(), point, m_owner.snap_settings(),
            modifiers.testFlag(Qt::AltModifier));
        m_owner.editor().add_point(target);
        m_owner.notify_status(QString("Point: %1, %2 mm").arg(target.x()).arg(target.y()));
    }
}

void POINT_DRAW_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape) {
        m_owner.activate_select();
        event.accept();
    }
}
