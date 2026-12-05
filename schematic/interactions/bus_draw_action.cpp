#include "bus_draw_action.h"

#include "editor_controller.h"
#include "snap.h"
#include "tool_manager.h"
#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>

void BUS_DRAW_ACTION::on_activate()
{
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
    m_owner.notify_status(
        QStringLiteral("总线：左键确定起点，再次左键确定终点（属性面板命名，如 A[7:0]） / Esc 退出"));
}

void BUS_DRAW_ACTION::on_deactivate()
{
    m_start.reset();
    QGuiApplication::restoreOverrideCursor();
}

void BUS_DRAW_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                     Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (button != Qt::LeftButton) {
        return;
    }
    const eda::core::Point2 target = wire_snap::resolve_cursor(
        m_owner.editor().document(), point, m_owner.snap_settings(),
        modifiers.testFlag(Qt::AltModifier), false);
    if (!m_start) {
        m_start = target;
        m_current = target;
    } else {
        if (!m_start->isApprox(target, 1e-9)) {
            m_owner.editor().add_bus(*m_start, target);
        }
        m_start.reset();
    }
    m_owner.refresh();
}

void BUS_DRAW_ACTION::on_mouse_move(const QPoint&, const eda::core::Point2& point,
                                    Qt::KeyboardModifiers modifiers)
{
    if (m_start) {
        m_current = wire_snap::resolve_cursor(m_owner.editor().document(), point,
                                              m_owner.snap_settings(),
                                              modifiers.testFlag(Qt::AltModifier), false);
        m_owner.refresh();
    }
}

void BUS_DRAW_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape) {
        m_start.reset();
        m_owner.activate_select();
        event.accept();
    }
}

std::vector<PREVIEW_PRIMITIVE> BUS_DRAW_ACTION::preview() const
{
    if (!m_start) {
        return {};
    }
    eda::core::Style style;
    style.stroke_color = 0xFF8E44AD;
    style.line_width = 0.6;
    return {{eda::core::Bus{*m_start, m_current, {}}, style}};
}

void BUS_ENTRY_DRAW_ACTION::on_activate()
{
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
    m_owner.notify_status(
        QStringLiteral("总线入口：左键确定总线侧，再次左键确定导线侧（导线侧网络名须为总线成员） / Esc 退出"));
}

void BUS_ENTRY_DRAW_ACTION::on_deactivate()
{
    m_start.reset();
    QGuiApplication::restoreOverrideCursor();
}

void BUS_ENTRY_DRAW_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                           Qt::MouseButton button,
                                           Qt::KeyboardModifiers modifiers)
{
    if (button != Qt::LeftButton) {
        return;
    }
    const eda::core::Point2 target = wire_snap::resolve_cursor(
        m_owner.editor().document(), point, m_owner.snap_settings(),
        modifiers.testFlag(Qt::AltModifier), false);
    if (!m_start) {
        m_start = target;
        m_current = target;
    } else {
        if (!m_start->isApprox(target, 1e-9)) {
            m_owner.editor().add_bus_entry(*m_start, target);
        }
        m_start.reset();
    }
    m_owner.refresh();
}

void BUS_ENTRY_DRAW_ACTION::on_mouse_move(const QPoint&, const eda::core::Point2& point,
                                          Qt::KeyboardModifiers modifiers)
{
    if (m_start) {
        m_current = wire_snap::resolve_cursor(m_owner.editor().document(), point,
                                              m_owner.snap_settings(),
                                              modifiers.testFlag(Qt::AltModifier), false);
        m_owner.refresh();
    }
}

void BUS_ENTRY_DRAW_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape) {
        m_start.reset();
        m_owner.activate_select();
        event.accept();
    }
}

std::vector<PREVIEW_PRIMITIVE> BUS_ENTRY_DRAW_ACTION::preview() const
{
    if (!m_start) {
        return {};
    }
    eda::core::Style style;
    style.stroke_color = 0xFF8E44AD;
    style.line_width = 0.25;
    return {{eda::core::BusEntry{*m_start, m_current}, style}};
}
