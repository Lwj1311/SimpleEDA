#ifndef NO_CONNECT_ACTION_H
#define NO_CONNECT_ACTION_H

#include "base_action.h"

// 放置空脚标记：单击在引脚位置放置 X 标记，抑制该引脚的未连接 ERC 告警。
class NO_CONNECT_ACTION : public BASE_ACTION {
public:
    using BASE_ACTION::BASE_ACTION;

    bool pin_snap_highlight() const override { return true; }

    void on_activate() override;
    void on_deactivate() override;
    void on_mouse_press(const QPoint&, const eda::core::Point2& point, Qt::MouseButton button,
                        Qt::KeyboardModifiers modifiers) override;
    void on_mouse_move(const QPoint&, const eda::core::Point2&, Qt::KeyboardModifiers) override {}
    void on_mouse_release(const QPoint&, const eda::core::Point2&, Qt::MouseButton,
                          Qt::KeyboardModifiers) override {}
    void on_key_press(QKeyEvent& event) override;
};

#endif
