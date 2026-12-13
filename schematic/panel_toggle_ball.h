#ifndef PANEL_TOGGLE_BALL_H
#define PANEL_TOGGLE_BALL_H

#include <QAbstractButton>

class QPropertyAnimation;

// 画布左右边缘的悬浮球：点击切换对应一侧的 Dock 面板组。
class PANEL_TOGGLE_BALL : public QAbstractButton {
    Q_OBJECT
    Q_PROPERTY(qreal hover_progress READ hover_progress WRITE set_hover_progress)
public:
    enum class Side {
        Left,
        Right,
    };

    explicit PANEL_TOGGLE_BALL(Side side, QWidget* parent = nullptr);

    // expanded 表示对应面板组当前可见：可见时箭头朝外（点击收起），隐藏时箭头朝内。
    void set_expanded(bool expanded);
    [[nodiscard]] bool is_expanded() const { return m_expanded; }
    [[nodiscard]] Side side() const { return m_side; }

    [[nodiscard]] qreal hover_progress() const { return m_hover_progress; }
    void set_hover_progress(qreal progress);

    [[nodiscard]] QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    Side m_side;
    bool m_expanded = true;
    qreal m_hover_progress = 0.0;
    QPropertyAnimation* m_hover_animation = nullptr;
};

#endif // PANEL_TOGGLE_BALL_H
