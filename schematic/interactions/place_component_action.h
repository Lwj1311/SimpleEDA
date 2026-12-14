#ifndef PLACE_COMPONENT_ACTION_H
#define PLACE_COMPONENT_ACTION_H

#include "base_action.h"
#include "component_library.h"

#include <cstdint>
#include <optional>

// 元器件放置工具：幽灵预览跟随光标，网格/引脚吸附，R 旋转、M 镜像、Esc/右键退出。
// 连续放置默认开启：一次左键放置后仍保持跟随，可继续点击放置。
class PLACE_COMPONENT_ACTION : public BASE_ACTION {
public:
    PLACE_COMPONENT_ACTION(ToolController& owner, COMPONENT_TEMPLATE templ);

    void on_activate() override;
    void on_deactivate() override;
    void on_mouse_press(const QPoint& screen, const eda::core::Point2& point,
                        Qt::MouseButton button, Qt::KeyboardModifiers modifiers) override;
    void on_mouse_move(const QPoint& screen, const eda::core::Point2& point,
                       Qt::KeyboardModifiers modifiers) override;
    void on_mouse_release(const QPoint& screen, const eda::core::Point2& point,
                          Qt::MouseButton button, Qt::KeyboardModifiers modifiers) override;
    void on_key_press(QKeyEvent& event) override;
    std::vector<PREVIEW_PRIMITIVE> preview() const override;

    // 在指定世界坐标直接放置一个器件（用于从元器件库拖拽落点）。
    void place_at(const eda::core::Point2& world);
    // 指定放置的单元索引；不指定时同质符号自动挑空闲单元。
    void set_target_section(std::uint32_t section) { m_target_section = section; }

private:
    [[nodiscard]] double rotation_degrees() const { return m_rotation_quarters * 90.0; }
    [[nodiscard]] eda::core::Point2 snapped(const eda::core::Point2& cursor) const;
    [[nodiscard]] eda::core::Component ghost() const;
    [[nodiscard]] std::vector<eda::core::Pin> world_pins(
        const eda::core::Component& component) const;
    void place();
    void exit_placement();

    COMPONENT_TEMPLATE m_template;
    eda::core::Point2 m_cursor = eda::core::Point2::Zero();
    int m_rotation_quarters = 0;
    bool m_mirrored = false;
    bool m_following = false;
    bool m_free = false;
    std::optional<std::uint32_t> m_target_section;
};

#endif // PLACE_COMPONENT_ACTION_H
