#include "rect_draw_action.h"

#include "editor_controller.h"
#include "snap.h"
#include "tool_manager.h"
#include <QGuiApplication>
#include <QCursor>
#include <QKeyEvent>

void RECT_DRAW_ACTION::on_activate()
{
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
}

void RECT_DRAW_ACTION::on_deactivate()
{
    m_first.reset();
    QGuiApplication::restoreOverrideCursor();
}

void RECT_DRAW_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                      Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (button == Qt::RightButton) {
        m_first.reset();
        m_owner.refresh();
        return;
    }
    if (button != Qt::LeftButton) {
        return;
    }
    const eda::core::Point2 target = wire_snap::resolve_cursor(
        m_owner.editor().document(), point, m_owner.snap_settings(),
        modifiers.testFlag(Qt::AltModifier));
    if (!m_first) {
        m_first = target;
        m_current = target;
    } else {
        if (!m_first->isApprox(target, 1e-9)) {
            m_owner.editor().add_rectangle(*m_first, target);
        }
        m_first.reset();
    }
    m_owner.refresh();
}

void RECT_DRAW_ACTION::on_mouse_move(const QPoint&, const eda::core::Point2& point,
                                     Qt::KeyboardModifiers modifiers)
{
    if (m_first) {
        m_current = wire_snap::resolve_cursor(m_owner.editor().document(), point,
                                              m_owner.snap_settings(),
                                              modifiers.testFlag(Qt::AltModifier));
        m_owner.refresh();
    }
}

void RECT_DRAW_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape) {
        m_first.reset();
        m_owner.activate_select();
        event.accept();
    }
}

std::vector<PREVIEW_PRIMITIVE> RECT_DRAW_ACTION::preview() const
{
    if (!m_first) {
        return {};
    }
    eda::core::Style style;
    style.stroke_color = 0xFF0078D4;
    const auto rect = eda::core::make_rect(*m_first, m_current);
    return {{eda::core::Rectangle{rect.min(), rect.diagonal()}, style}};
}
