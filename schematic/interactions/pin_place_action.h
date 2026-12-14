#ifndef PIN_PLACE_ACTION_H
#define PIN_PLACE_ACTION_H

#include "base_action.h"
#include <optional>

// 符号编辑器里的引脚放置工具：按下定引脚端点，拖拽方向定朝向、长度定引脚长度
// （0.635 mm 倍数，最短 1.27 mm），松开落库为无父对象的 Pin。
class PIN_PLACE_ACTION : public BASE_ACTION {
public:
    using BASE_ACTION::BASE_ACTION;

    bool pin_snap_highlight() const override { return true; }

    void on_activate() override;
    void on_deactivate() override;
    void on_mouse_press(const QPoint&, const eda::core::Point2& point, Qt::MouseButton button,
                        Qt::KeyboardModifiers modifiers) override;
    void on_mouse_move(const QPoint&, const eda::core::Point2& point,
                       Qt::KeyboardModifiers modifiers) override;
    void on_mouse_release(const QPoint&, const eda::core::Point2& point, Qt::MouseButton button,
                          Qt::KeyboardModifiers modifiers) override;
    void on_key_press(QKeyEvent& event) override;
    std::vector<PREVIEW_PRIMITIVE> preview() const override;

private:
    // 由当前拖拽推导出的候选引脚；拖拽过短时返回空。
    [[nodiscard]] std::optional<eda::core::Pin> candidate_pin();
    // 落库前校验：端点重合、类别引脚上限。
    [[nodiscard]] bool can_place(const eda::core::Pin& pin);

    std::optional<eda::core::Point2> m_tip;
    eda::core::Point2 m_current = eda::core::Point2::Zero();
};

#endif