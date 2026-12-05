#ifndef PORT_PLACE_ACTION_H
#define PORT_PLACE_ACTION_H

#include "base_action.h"
#include <QString>

// 端口放置工具：左键在引脚/导线位置放置端口，名称自动递增（P1、P2…）。
// 端口命名所在网络，且端口名优先于网络标签名。
class PORT_PLACE_ACTION : public BASE_ACTION {
public:
    using BASE_ACTION::BASE_ACTION;

    bool pin_snap_highlight() const override { return true; }

    void on_activate() override;
    void on_deactivate() override;
    void on_mouse_press(const QPoint&, const eda::core::Point2&, Qt::MouseButton,
                        Qt::KeyboardModifiers) override;
    void on_mouse_move(const QPoint&, const eda::core::Point2&, Qt::KeyboardModifiers) override;
    void on_mouse_release(const QPoint&, const eda::core::Point2&, Qt::MouseButton,
                          Qt::KeyboardModifiers) override {}
    void on_key_press(QKeyEvent&) override;
    std::vector<PREVIEW_PRIMITIVE> preview() const override;

private:
    QString next_name() const;
    eda::core::Point2 m_cursor = eda::core::Point2::Zero();
    bool m_has_cursor = false;
};

#endif // PORT_PLACE_ACTION_H
