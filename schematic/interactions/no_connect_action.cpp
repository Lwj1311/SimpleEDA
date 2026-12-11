#include "no_connect_action.h"

#include "editor_controller.h"
#include "snap.h"
#include "tool_manager.h"
#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QString>

void NO_CONNECT_ACTION::on_activate()
{
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
}

void NO_CONNECT_ACTION::on_deactivate()
{
    QGuiApplication::restoreOverrideCursor();
}

void NO_CONNECT_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                       Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (button != Qt::LeftButton) {
        return;
    }
    // 优先吸附到引脚，确保标记与引脚端点严格重合。
    const eda::core::Point2 target = wire_snap::resolve_cursor(
        m_owner.editor().document(), point, m_owner.snap_settings(),
        modifiers.testFlag(Qt::AltModifier));
    if (m_owner.editor().add_no_connect(target)) {
        m_owner.notify_status(QString("No Connect: %1, %2 mm").arg(target.x()).arg(target.y()));
    }
}

void NO_CONNECT_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape) {
        m_owner.activate_select();
        event.accept();
    }
}
