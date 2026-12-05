#include "text_draw_action.h"

#include "editor_controller.h"
#include "snap.h"
#include "tool_manager.h"
#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QTimer>

void TEXT_DRAW_ACTION::on_activate()
{
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
    m_owner.notify_status(QStringLiteral("文字：左键放置（属性面板编辑内容与字高） / Esc 退出"));
}

void TEXT_DRAW_ACTION::on_deactivate()
{
    QGuiApplication::restoreOverrideCursor();
}

void TEXT_DRAW_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                      Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (button != Qt::LeftButton) {
        return;
    }
    const eda::core::Point2 target = wire_snap::resolve_cursor(
        m_owner.editor().document(), point, m_owner.snap_settings(),
        modifiers.testFlag(Qt::AltModifier), false);
    const eda::core::ObjectId id = m_owner.editor().add_text("Text", target);
    if (!id) {
        return;
    }
    m_owner.editor().select_only(id);
    m_owner.notify_status(QStringLiteral("已放置文字（连续放置：继续左键点击，Esc 退出）"));
    m_owner.refresh();
}

void TEXT_DRAW_ACTION::on_mouse_move(const QPoint&, const eda::core::Point2& point,
                                     Qt::KeyboardModifiers modifiers)
{
    m_cursor = wire_snap::resolve_cursor(m_owner.editor().document(), point,
                                         m_owner.snap_settings(),
                                         modifiers.testFlag(Qt::AltModifier), false);
    m_has_cursor = true;
    m_owner.refresh();
}

void TEXT_DRAW_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape) {
        ToolController* owner = &m_owner;
        QTimer::singleShot(0, owner, [owner] { owner->activate_select(); });
        event.accept();
    }
}

std::vector<PREVIEW_PRIMITIVE> TEXT_DRAW_ACTION::preview() const
{
    if (!m_has_cursor) {
        return {};
    }
    eda::core::Text text;
    text.position = m_cursor;
    text.text = "Text";
    eda::core::Style style;
    style.stroke_color = 0xFF404040;
    style.line_width = 0.12;
    return {{eda::core::Entity{std::move(text)}, style}};
}
