#ifndef TEXT_DRAW_ACTION_H
#define TEXT_DRAW_ACTION_H

#include "base_action.h"

// 文字放置工具：左键放置装饰文本（默认 "Text"），属性面板可编辑内容与字高。
class TEXT_DRAW_ACTION : public BASE_ACTION {
public:
    using BASE_ACTION::BASE_ACTION;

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
    eda::core::Point2 m_cursor = eda::core::Point2::Zero();
    bool m_has_cursor = false;
};

#endif // TEXT_DRAW_ACTION_H
