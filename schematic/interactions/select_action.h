#ifndef SELECT_ACTION_H
#define SELECT_ACTION_H

#include "base_action.h"
#include <optional>

class SELECT_ACTION : public BASE_ACTION {
public:
    using BASE_ACTION::BASE_ACTION;

    void on_mouse_press(const QPoint& screen, const eda::core::Point2& point,
                        Qt::MouseButton button, Qt::KeyboardModifiers modifiers) override;
    void on_mouse_move(const QPoint& screen, const eda::core::Point2& point,
                       Qt::KeyboardModifiers modifiers) override;
    void on_mouse_release(const QPoint& screen, const eda::core::Point2& point,
                          Qt::MouseButton button, Qt::KeyboardModifiers modifiers) override;
    void on_key_press(QKeyEvent& event) override;
    std::vector<PREVIEW_PRIMITIVE> preview() const override;
    std::vector<eda::core::ObjectId> hidden_ids() const override;
    // 仅导线端点拖拽会吸附到引脚，其余拖动/框选不需要引脚高亮。
    bool pin_snap_highlight() const override
    {
        return m_mode == Mode::DraggingWireEndpoint && m_wire_drag_active;
    }

private:
    enum class Mode { Idle, Pressed, Dragging, BoxSelecting, DraggingWireEndpoint };

    // 拖动移动实际生效的对象 ID（Pin 重定向到父器件并包含其子对象）。
    [[nodiscard]] std::vector<eda::core::ObjectId> move_target_ids() const;
    // 按网格吸附拖动坐标（位移取整到网格的整数倍）；free 对应按住 Alt 的自由移动。
    [[nodiscard]] eda::core::Point2 snapped_move_point(const eda::core::Point2& point,
                                                      bool free) const;

    struct WireEndpointHit {
        eda::core::ObjectId id;
        bool move_start = false;
        eda::core::Point2 grabbed = eda::core::Point2::Zero();
        eda::core::Point2 other = eda::core::Point2::Zero();
    };

    [[nodiscard]] std::optional<WireEndpointHit> find_wire_endpoint(
        const eda::core::Point2& point) const;
    bool dragged_far_enough(const QPoint& screen) const;
    void reset_interaction();

    Mode m_mode = Mode::Idle;
    QPoint m_start_screen;
    eda::core::Point2 m_start = eda::core::Point2::Zero();
    eda::core::Point2 m_current = eda::core::Point2::Zero();
    eda::core::ObjectId m_hit;

    eda::core::ObjectId m_wire_id;
    bool m_moving_start = false;
    bool m_wire_drag_active = false;
    eda::core::Point2 m_fixed_endpoint = eda::core::Point2::Zero();
    eda::core::Point2 m_other_endpoint = eda::core::Point2::Zero();
};

#endif
