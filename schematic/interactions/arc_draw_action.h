#ifndef ARC_DRAW_ACTION_H
#define ARC_DRAW_ACTION_H

#include "base_action.h"
#include <optional>

// 圆弧绘制：第一次左键圆心，第二次左键起点（半径与起始角），第三次左键终止角。
// 圆弧按逆时针从起点扫向终点。
class ARC_DRAW_ACTION : public BASE_ACTION {
public:
    using BASE_ACTION::BASE_ACTION;

    bool pin_snap_highlight() const override { return true; }

    void on_activate() override;
    void on_deactivate() override;
    void on_mouse_press(const QPoint&, const eda::core::Point2& point, Qt::MouseButton button,
                        Qt::KeyboardModifiers modifiers) override;
    void on_mouse_move(const QPoint&, const eda::core::Point2& point,
                       Qt::KeyboardModifiers modifiers) override;
    void on_mouse_release(const QPoint&, const eda::core::Point2&, Qt::MouseButton,
                          Qt::KeyboardModifiers) override {}
    void on_key_press(QKeyEvent& event) override;
    std::vector<PREVIEW_PRIMITIVE> preview() const override;

private:
    void reset_state();

    std::optional<eda::core::Point2> m_center;
    std::optional<double> m_start_angle;
    double m_radius = 0.0;
    eda::core::Point2 m_current = eda::core::Point2::Zero();
};

#endif // ARC_DRAW_ACTION_H
