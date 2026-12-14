#include "port_place_action.h"

#include "editor_controller.h"
#include "snap.h"
#include "tool_manager.h"
#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QTimer>
#include <utility>

PORT_PLACE_ACTION::PORT_PLACE_ACTION(ToolController& owner) : BASE_ACTION(owner) {}

PORT_PLACE_ACTION::PORT_PLACE_ACTION(ToolController& owner, QString fixed_name,
                                     eda::core::PortDirection direction)
    : BASE_ACTION(owner), m_fixed_name(std::move(fixed_name)), m_direction(direction)
{
}

namespace {

eda::core::Style preview_style()
{
    eda::core::Style style;
    style.stroke_color = 0xFFB35C00;
    style.line_width = 0.12;
    return style;
}

} // namespace

void PORT_PLACE_ACTION::on_activate()
{
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
    m_owner.notify_status(
        QStringLiteral("端口：左键放置（属性面板可重命名） / Alt 自由坐标 / Esc 退出"));
}

void PORT_PLACE_ACTION::on_deactivate()
{
    QGuiApplication::restoreOverrideCursor();
}

void PORT_PLACE_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                       Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (button != Qt::LeftButton) {
        return;
    }
    const eda::core::Point2 target = wire_snap::resolve_cursor(
        m_owner.editor().document(), point, m_owner.snap_settings(),
        modifiers.testFlag(Qt::AltModifier));
    const QString name = next_name();
    const eda::core::ObjectId id =
        m_owner.editor().add_port(name.toStdString(), target, m_direction);
    if (!id) {
        return;
    }
    m_owner.editor().select_only(id);
    m_owner.notify_status(
        QStringLiteral("已放置端口 %1（连续放置：继续左键点击，Esc 退出）").arg(name));
    m_owner.refresh();
}

void PORT_PLACE_ACTION::on_mouse_move(const QPoint&, const eda::core::Point2& point,
                                      Qt::KeyboardModifiers modifiers)
{
    m_cursor = wire_snap::resolve_cursor(m_owner.editor().document(), point,
                                         m_owner.snap_settings(),
                                         modifiers.testFlag(Qt::AltModifier));
    m_has_cursor = true;
    m_owner.refresh();
}

void PORT_PLACE_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape) {
        ToolController* owner = &m_owner;
        QTimer::singleShot(0, owner, [owner] { owner->activate_select(); });
        event.accept();
    }
}

std::vector<PREVIEW_PRIMITIVE> PORT_PLACE_ACTION::preview() const
{
    if (!m_has_cursor) {
        return {};
    }
    eda::core::Port port;
    port.position = m_cursor;
    port.name = next_name().toStdString();
    port.direction = m_direction;
    return {{eda::core::Entity{std::move(port)}, preview_style()}};
}

QString PORT_PLACE_ACTION::next_name() const
{
    if (!m_fixed_name.isEmpty()) {
        return m_fixed_name;
    }
    int next = 1;
    for (const auto& [id, object] : m_owner.editor().document().objects()) {
        (void)id;
        const auto* port = std::get_if<eda::core::Port>(&object.entity);
        if (port == nullptr) {
            continue;
        }
        const QString name = QString::fromStdString(port->name);
        if (!name.startsWith(QLatin1Char('P'))) {
            continue;
        }
        bool ok = false;
        const int value = name.mid(1).toInt(&ok);
        if (ok && value >= next) {
            next = value + 1;
        }
    }
    return QStringLiteral("P%1").arg(next);
}
