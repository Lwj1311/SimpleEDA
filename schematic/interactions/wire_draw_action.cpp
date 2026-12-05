#include "wire_draw_action.h"

#include "editor_controller.h"
#include "snap.h"
#include "tool_manager.h"
#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QTimer>

namespace {

eda::core::Style preview_style()
{
    eda::core::Style style;
    style.stroke_color = 0xFF0078D4;
    style.line_width = 0.2;
    return style;
}

} // namespace

void WIRE_DRAW_ACTION::on_activate()
{
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
    // 整条折线共用一次撤销事务，逐段落点即时可见。
    m_owner.editor().begin_wire_group();
    m_owner.notify_status(
        QStringLiteral("布线：左键确定起点（Shift 或“正交”按钮约束走线，Alt 自由坐标） / Esc 取消"));
}

void WIRE_DRAW_ACTION::on_deactivate()
{
    m_start.reset();
    m_owner.editor().end_wire_group();
    QGuiApplication::restoreOverrideCursor();
}

void WIRE_DRAW_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                      Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (button == Qt::RightButton) {
        exit_drawing();
        return;
    }
    if (button != Qt::LeftButton) {
        return;
    }

    const bool constrain =
        modifiers.testFlag(Qt::ShiftModifier) || m_owner.orthogonal_mode();
    const eda::core::Point2 target =
        snapped(point, modifiers.testFlag(Qt::AltModifier), constrain);
    if (!m_start) {
        m_start = target;
        m_current = target;
        m_owner.notify_status(
            QStringLiteral("布线：左键确定落点（Shift 或“正交”按钮约束走线，Alt 自由坐标） / Esc 取消"));
        m_owner.refresh();
        return;
    }

    if (!m_start->isApprox(target, 1e-9)) {
        const eda::core::ObjectId id = m_owner.editor().add_wire(*m_start, target);
        if (id) {
            // 以落点为新起点，支持连续折线。
            m_start = target;
            m_current = target;
            m_owner.notify_status(QStringLiteral("布线：继续左键落点，Esc / 右键结束"));
        }
    }
    m_owner.refresh();
}

void WIRE_DRAW_ACTION::on_mouse_move(const QPoint&, const eda::core::Point2& point,
                                     Qt::KeyboardModifiers modifiers)
{
    if (!m_start) {
        return;
    }
    const bool constrain =
        modifiers.testFlag(Qt::ShiftModifier) || m_owner.orthogonal_mode();
    m_current = snapped(point, modifiers.testFlag(Qt::AltModifier), constrain);
    m_owner.refresh();
}

void WIRE_DRAW_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape) {
        exit_drawing();
        event.accept();
    }
}

std::vector<PREVIEW_PRIMITIVE> WIRE_DRAW_ACTION::preview() const
{
    if (!m_start) {
        return {};
    }
    return {{eda::core::Entity{eda::core::Wire{*m_start, m_current}}, preview_style()}};
}

eda::core::Point2 WIRE_DRAW_ACTION::snapped(const eda::core::Point2& cursor,
                                            bool free_coordinate,
                                            bool constrain_direction) const
{
    const eda::core::Point2 anchor = m_start.value_or(cursor);
    return wire_snap::resolve(m_owner.editor().document(), cursor, anchor,
                              m_owner.snap_settings(), free_coordinate,
                              constrain_direction && m_start.has_value());
}

void WIRE_DRAW_ACTION::exit_drawing()
{
    m_start.reset();
    // set_current_action 会销毁当前 action，延迟到事件循环再切换，避免自毁。
    ToolController* owner = &m_owner;
    QTimer::singleShot(0, owner, [owner] { owner->activate_select(); });
}
