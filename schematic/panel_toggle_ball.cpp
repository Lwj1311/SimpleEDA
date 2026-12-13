#include "panel_toggle_ball.h"

#include <QEnterEvent>
#include <QGraphicsDropShadowEffect>
#include <QPainter>
#include <QPropertyAnimation>
#include <algorithm>
#include <cmath>

namespace {

// 与画布图框一致的蓝灰配色。
const QColor kBallFill(0xFF, 0xFF, 0xFF);
const QColor kBallBorder(0x9F, 0xB4, 0xC7);
const QColor kBallAccent(0x2C, 0x65, 0x9A);
const QColor kBallArrow(0x27, 0x5A, 0x88);

constexpr int kBallSize = 30;

QColor blend(const QColor& from, const QColor& to, qreal progress)
{
    const qreal t = std::clamp(progress, 0.0, 1.0);
    const auto mix = [t](int a, int b) {
        return static_cast<int>(std::lround(a + (b - a) * t));
    };
    return QColor(mix(from.red(), to.red()), mix(from.green(), to.green()),
                  mix(from.blue(), to.blue()),
                  mix(from.alpha(), to.alpha()));
}

} // namespace

PANEL_TOGGLE_BALL::PANEL_TOGGLE_BALL(Side side, QWidget* parent)
    : QAbstractButton(parent)
    , m_side(side)
{
    setObjectName(side == Side::Left ? QStringLiteral("LeftPanelToggleBall")
                                     : QStringLiteral("RightPanelToggleBall"));
    setFixedSize(kBallSize, kBallSize);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    setAttribute(Qt::WA_Hover, true);
    setToolTip(QStringLiteral("隐藏面板"));
    setAccessibleName(side == Side::Left ? QStringLiteral("左侧面板开关")
                                         : QStringLiteral("右侧面板开关"));

    auto* shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(10.0);
    shadow->setOffset(0.0, 2.0);
    shadow->setColor(QColor(30, 58, 85, 90));
    setGraphicsEffect(shadow);

    m_hover_animation = new QPropertyAnimation(this, "hover_progress", this);
    m_hover_animation->setDuration(120);
    m_hover_animation->setEasingCurve(QEasingCurve::OutCubic);
}

void PANEL_TOGGLE_BALL::set_expanded(bool expanded)
{
    if (m_expanded == expanded) {
        return;
    }
    m_expanded = expanded;
    setToolTip(expanded ? QStringLiteral("隐藏面板") : QStringLiteral("显示面板"));
    update();
}

void PANEL_TOGGLE_BALL::set_hover_progress(qreal progress)
{
    m_hover_progress = std::clamp(progress, 0.0, 1.0);
    update();
}

QSize PANEL_TOGGLE_BALL::sizeHint() const
{
    return QSize(kBallSize, kBallSize);
}

void PANEL_TOGGLE_BALL::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF circle = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);
    const qreal progress = isDown() ? 1.0 : m_hover_progress;
    QColor fill = blend(kBallFill, kBallAccent, progress);
    fill.setAlpha(static_cast<int>(std::lround(235 + 20 * progress)));
    QColor border = blend(kBallBorder, kBallAccent, progress);

    painter.setPen(QPen(border, 1.2));
    painter.setBrush(fill);
    painter.drawEllipse(circle);

    // 箭头方向表示点击后的动作：可见时朝画布外侧收起，隐藏时朝内侧展开。
    const bool point_left = m_side == Side::Left ? m_expanded : !m_expanded;
    const qreal direction = point_left ? -1.0 : 1.0;
    QColor arrow = blend(kBallArrow, Qt::white, progress);
    painter.setPen(QPen(arrow, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const qreal cx = width() * 0.5;
    const qreal cy = height() * 0.5;
    painter.drawLine(QPointF(cx - direction * 2.5, cy - 5.0),
                     QPointF(cx + direction * 2.5, cy));
    painter.drawLine(QPointF(cx + direction * 2.5, cy),
                     QPointF(cx - direction * 2.5, cy + 5.0));
}

void PANEL_TOGGLE_BALL::enterEvent(QEnterEvent* event)
{
    m_hover_animation->stop();
    m_hover_animation->setStartValue(m_hover_progress);
    m_hover_animation->setEndValue(1.0);
    m_hover_animation->start();
    QAbstractButton::enterEvent(event);
}

void PANEL_TOGGLE_BALL::leaveEvent(QEvent* event)
{
    m_hover_animation->stop();
    m_hover_animation->setStartValue(m_hover_progress);
    m_hover_animation->setEndValue(0.0);
    m_hover_animation->start();
    QAbstractButton::leaveEvent(event);
}
