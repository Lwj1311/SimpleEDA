#include "net_label_action.h"

#include "editor_controller.h"
#include "snap.h"
#include "tool_manager.h"
#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QTimer>
#include <utility>

namespace {

eda::core::Point2 snapped_position(const eda::core::Document& document,
                                   const eda::core::Point2& cursor, bool free_coordinate,
                                   const SNAP_SETTINGS& settings)
{
    return wire_snap::resolve_cursor(document, cursor, settings, free_coordinate);
}

eda::core::Style preview_style()
{
    eda::core::Style style;
    style.stroke_color = 0xFF1E6F5C;
    style.line_width = 0.12;
    return style;
}

} // namespace

void NET_LABEL_ACTION::on_activate()
{
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
    m_owner.notify_status(
        QStringLiteral("网络标签：左键放置（属性面板可重命名） / Alt 自由坐标 / Esc 退出"));
}

void NET_LABEL_ACTION::on_deactivate()
{
    QGuiApplication::restoreOverrideCursor();
}

void NET_LABEL_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                      Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (button != Qt::LeftButton) {
        return;
    }
    const eda::core::Point2 target = snapped_position(
        m_owner.editor().document(), point, modifiers.testFlag(Qt::AltModifier),
        m_owner.snap_settings());
    const QString text = next_text();
    const eda::core::ObjectId id =
        m_owner.editor().add_net_label(text.toStdString(), target);
    if (!id) {
        return;
    }
    m_owner.editor().select_only(id);
    m_owner.notify_status(
        QStringLiteral("已放置网络标签 %1（连续放置：继续左键点击，Esc 退出）").arg(text));
    m_owner.refresh();
}

void NET_LABEL_ACTION::on_mouse_move(const QPoint&, const eda::core::Point2& point,
                                     Qt::KeyboardModifiers modifiers)
{
    m_cursor = snapped_position(m_owner.editor().document(), point,
                                modifiers.testFlag(Qt::AltModifier), m_owner.snap_settings());
    m_has_cursor = true;
    m_owner.refresh();
}

void NET_LABEL_ACTION::on_mouse_release(const QPoint&, const eda::core::Point2&, Qt::MouseButton,
                                        Qt::KeyboardModifiers)
{
}

void NET_LABEL_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape) {
        ToolController* owner = &m_owner;
        QTimer::singleShot(0, owner, [owner] { owner->activate_select(); });
        event.accept();
    }
}

std::vector<PREVIEW_PRIMITIVE> NET_LABEL_ACTION::preview() const
{
    if (!m_has_cursor) {
        return {};
    }
    eda::core::NetLabel label;
    label.position = m_cursor;
    label.text = next_text().toStdString();
    return {{eda::core::Entity{std::move(label)}, preview_style()}};
}

QString NET_LABEL_ACTION::next_text() const
{
    int next = 1;
    for (const auto& [id, object] : m_owner.editor().document().objects()) {
        (void)id;
        const auto* label = std::get_if<eda::core::NetLabel>(&object.entity);
        if (label == nullptr) {
            continue;
        }
        const QString text = QString::fromStdString(label->text);
        if (!text.startsWith(QStringLiteral("NET"))) {
            continue;
        }
        bool ok = false;
        const int value = text.mid(3).toInt(&ok);
        if (ok && value >= next) {
            next = value + 1;
        }
    }
    return QStringLiteral("NET%1").arg(next);
}
