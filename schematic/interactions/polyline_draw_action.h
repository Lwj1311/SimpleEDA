#ifndef POLYLINE_DRAW_ACTION_H
#define POLYLINE_DRAW_ACTION_H

#include "base_action.h"
#include <vector>

// 折线绘制：左键依次添加顶点，右键或 Enter 完成；Esc 取消并退出。
class POLYLINE_DRAW_ACTION : public BASE_ACTION {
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
    void finish();

    std::vector<eda::core::Point2> m_points;
    eda::core::Point2 m_current = eda::core::Point2::Zero();
};

#endif // POLYLINE_DRAW_ACTION_H
