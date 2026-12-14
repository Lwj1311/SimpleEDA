#include "pin_place_action.h"

#include "editor_controller.h"
#include "snap.h"
#include "tool_manager.h"

#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>
#include <algorithm>
#include <cmath>
#include <string>

namespace {

// 引脚长度步进与最短长度（KiCad 惯例：0.635 mm 的倍数）。
constexpr double kPinStep = 0.635;
constexpr double kMinPinLength = 1.27;
constexpr double kEndPointTolerance = 1e-6;

eda::core::PinOrientation orientation_of(const eda::core::Vector2& direction)
{
    if (direction.x() > 0.5) {
        return eda::core::PinOrientation::Right;
    }
    if (direction.x() < -0.5) {
        return eda::core::PinOrientation::Left;
    }
    if (direction.y() > 0.5) {
        return eda::core::PinOrientation::Up;
    }
    return eda::core::PinOrientation::Down;
}

bool is_all_digits(const std::string& text)
{
    return !text.empty() &&
           std::all_of(text.begin(), text.end(),
                       [](char value) { return value >= '0' && value <= '9'; });
}

// 章节内最大数字编号 + 1；非数字编号（如 "A"）不参与。
std::string next_pin_number(const eda::core::Document& document)
{
    int maximum = 0;
    for (const auto& [id, object] : document.objects()) {
        (void)id;
        const auto* pin = std::get_if<eda::core::Pin>(&object.entity);
        if (pin == nullptr || !is_all_digits(pin->number)) {
            continue;
        }
        maximum = std::max(maximum, std::stoi(pin->number));
    }
    return std::to_string(maximum + 1);
}

// 已有引脚的两端（连接端点与内端点）；新引脚任一端与之重合都算冲突。
bool endpoint_taken(const eda::core::Document& document, const eda::core::Point2& point,
                    const eda::core::Point2& other_end)
{
    for (const auto& [id, object] : document.objects()) {
        (void)id;
        const auto* pin = std::get_if<eda::core::Pin>(&object.entity);
        if (pin == nullptr) {
            continue;
        }
        const eda::core::Point2 inner =
            pin->position + eda::core::orientation_direction(pin->orientation) * pin->length;
        for (const eda::core::Point2& existing : {pin->position, inner}) {
            if (existing.isApprox(point, kEndPointTolerance) ||
                existing.isApprox(other_end, kEndPointTolerance)) {
                return true;
            }
        }
    }
    return false;
}

int pin_count(const eda::core::Document& document)
{
    int count = 0;
    for (const auto& [id, object] : document.objects()) {
        (void)id;
        if (std::get_if<eda::core::Pin>(&object.entity) != nullptr) {
            ++count;
        }
    }
    return count;
}

} // namespace

void PIN_PLACE_ACTION::on_activate()
{
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
    m_owner.notify_status(QObject::tr("放置引脚：按下定端点，拖拽定朝向与长度"));
}

void PIN_PLACE_ACTION::on_deactivate()
{
    m_tip.reset();
    QGuiApplication::restoreOverrideCursor();
}

void PIN_PLACE_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                     Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (button != Qt::LeftButton) {
        return;
    }
    const eda::core::Point2 target = wire_snap::resolve_cursor(
        m_owner.editor().document(), point, m_owner.snap_settings(),
        modifiers.testFlag(Qt::AltModifier));
    m_tip = target;
    m_current = target;
    m_owner.refresh();
}

void PIN_PLACE_ACTION::on_mouse_move(const QPoint&, const eda::core::Point2& point,
                                    Qt::KeyboardModifiers modifiers)
{
    if (!m_tip) {
        return;
    }
    m_current = wire_snap::resolve_cursor(m_owner.editor().document(), point,
                                          m_owner.snap_settings(),
                                          modifiers.testFlag(Qt::AltModifier), false);
    m_owner.refresh();
}

void PIN_PLACE_ACTION::on_mouse_release(const QPoint&, const eda::core::Point2& point,
                                       Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (button != Qt::LeftButton || !m_tip) {
        return;
    }
    m_current = wire_snap::resolve_cursor(m_owner.editor().document(), point,
                                          m_owner.snap_settings(),
                                          modifiers.testFlag(Qt::AltModifier), false);
    const auto pin = candidate_pin();
    if (!pin) {
        m_owner.notify_status(QObject::tr("引脚过短：长度至少 1.27 mm"));
        m_tip.reset();
        m_owner.refresh();
        return;
    }
    if (!can_place(*pin)) {
        m_tip.reset();
        m_owner.refresh();
        return;
    }
    const eda::core::ObjectId id = m_owner.editor().add_symbol_pin(*pin);
    if (id) {
        m_owner.editor().select_only(id);
        m_owner.notify_status(QObject::tr("已放置引脚 %1")
                                  .arg(QString::fromStdString(pin->number)));
    }
    m_tip.reset();
    m_owner.refresh();
}

void PIN_PLACE_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape && m_tip) {
        m_tip.reset();
        m_owner.refresh();
        event.accept();
    }
}

std::optional<eda::core::Pin> PIN_PLACE_ACTION::candidate_pin()
{
    if (!m_tip) {
        return std::nullopt;
    }
    const eda::core::Vector2 delta = m_current - *m_tip;
    const double raw_length = std::max(std::abs(delta.x()), std::abs(delta.y()));
    if (raw_length < kPinStep) {
        return std::nullopt;
    }

    eda::core::Vector2 direction = eda::core::Vector2::Zero();
    if (std::abs(delta.x()) >= std::abs(delta.y())) {
        direction = eda::core::Vector2(delta.x() >= 0.0 ? 1.0 : -1.0, 0.0);
    } else {
        direction = eda::core::Vector2(0.0, delta.y() >= 0.0 ? 1.0 : -1.0);
    }

    // 长度按 0.635 mm 步进，最短 1.27 mm。
    const double steps = std::max(2.0, std::round(raw_length / kPinStep));
    const double length = steps * kPinStep;
    if (length < kMinPinLength) {
        return std::nullopt;
    }

    eda::core::Pin pin;
    pin.parent_id = {};
    pin.position = *m_tip;
    pin.orientation = orientation_of(direction);
    pin.length = length;
    pin.number = next_pin_number(m_owner.editor().document());
    return pin;
}

bool PIN_PLACE_ACTION::can_place(const eda::core::Pin& pin)
{
    const int limit = m_owner.symbol_pin_limit();
    if (limit < 0) {
        m_owner.notify_status(QObject::tr("图框符号不支持引脚"));
        return false;
    }
    if (limit > 0 && pin_count(m_owner.editor().document()) >= limit) {
        m_owner.notify_status(QObject::tr("电源/端口符号只能有一个引脚"));
        return false;
    }

    const auto& document = m_owner.editor().document();
    const eda::core::Point2 inner =
        pin.position + eda::core::orientation_direction(pin.orientation) * pin.length;
    if (endpoint_taken(document, pin.position, inner)) {
        m_owner.notify_status(QObject::tr("引脚端点与已有引脚重合"));
        return false;
    }
    return true;
}

std::vector<PREVIEW_PRIMITIVE> PIN_PLACE_ACTION::preview() const
{
    if (!m_tip) {
        return {};
    }
    const eda::core::Vector2 delta = m_current - *m_tip;
    const double raw_length = std::max(std::abs(delta.x()), std::abs(delta.y()));
    if (raw_length < kPinStep) {
        return {};
    }
    eda::core::Vector2 direction = eda::core::Vector2::Zero();
    if (std::abs(delta.x()) >= std::abs(delta.y())) {
        direction = eda::core::Vector2(delta.x() >= 0.0 ? 1.0 : -1.0, 0.0);
    } else {
        direction = eda::core::Vector2(0.0, delta.y() >= 0.0 ? 1.0 : -1.0);
    }
    const double steps = std::max(2.0, std::round(raw_length / kPinStep));

    eda::core::Pin pin;
    pin.parent_id = {};
    pin.position = *m_tip;
    pin.orientation = orientation_of(direction);
    pin.length = steps * kPinStep;

    eda::core::Style style;
    style.stroke_color = 0xFF0078D4;
    return {{pin, style}};
}