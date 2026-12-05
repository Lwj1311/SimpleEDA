#ifndef WIRE_DRAW_ACTION_H
#define WIRE_DRAW_ACTION_H

#include "base_action.h"
#include <optional>

// 导线绘制工具：左键确定起点后跟随光标，再次左键提交一段导线并以落点续画；
// 吸附优先级为引脚端点 > 1.27mm 网格 > Alt 自由坐标；按住 Shift 约束为水平/垂直/45°。
// 自动连接点（Junction）由 EditorController::add_wire 在同一事务内插入。
class WIRE_DRAW_ACTION : public BASE_ACTION {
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
    [[nodiscard]] eda::core::Point2 snapped(const eda::core::Point2& cursor,
                                            bool free_coordinate,
                                            bool constrain_direction) const;
    void exit_drawing();

    std::optional<eda::core::Point2> m_start;
    eda::core::Point2 m_current = eda::core::Point2::Zero();
};

#endif // WIRE_DRAW_ACTION_H
