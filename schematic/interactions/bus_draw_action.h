#ifndef BUS_DRAW_ACTION_H
#define BUS_DRAW_ACTION_H

#include "base_action.h"
#include <optional>

// 总线绘制工具：两次左键确定一条总线线段，属性面板可命名（如 A[7:0]）。
class BUS_DRAW_ACTION : public BASE_ACTION {
public:
    using BASE_ACTION::BASE_ACTION;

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
    std::optional<eda::core::Point2> m_start;
    eda::core::Point2 m_current = eda::core::Point2::Zero();
};

// 总线入口绘制工具：第一次左键确定总线侧，第二次确定导线侧。
class BUS_ENTRY_DRAW_ACTION : public BASE_ACTION {
public:
    using BASE_ACTION::BASE_ACTION;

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
    std::optional<eda::core::Point2> m_start;
    eda::core::Point2 m_current = eda::core::Point2::Zero();
};

#endif // BUS_DRAW_ACTION_H
