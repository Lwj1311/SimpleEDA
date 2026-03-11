#ifndef SELECT_ACTION_H
#define SELECT_ACTION_H

#include "base_action.h"
#include <QPoint>
#include <selection_mask.h>
#include <core/core_basic_types.h>

namespace eda::graphics {
    class VIEW_ITEM;
}

class SCHEMATIC_CONTEXT;

enum class InteractionMode {
    IDLE,           // 空闲
    WAIT_DRAG,      // 按下了，但在移动超过阈值前不确定是点选还是拖动
    DRAGGING,       // 正在拖动图元
    BOX_SELECTING   // 正在拉框
};

class SELECT_ACTION : public BASE_ACTION {
public:
    SELECT_ACTION() = default;
    virtual ~SELECT_ACTION() = default;

    void onActivate(SCHEMATIC_CONTEXT* ctx) override;
    void onDeactivate(SCHEMATIC_CONTEXT* ctx) override;

    void onMousePress(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) override;
    void onMouseMove(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) override;
    void onMouseRelease(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) override;
    void onKeyPress(QKeyEvent* event, SCHEMATIC_CONTEXT* ctx) override;

    private:
    void handleDragging(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx);
    void handleBoxSelecting(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx);
    POINT2D calculateInternalDelta(const QPoint& last, const QPoint& current, SCHEMATIC_CONTEXT* ctx);
   

private:
    InteractionMode m_mode = InteractionMode::IDLE;
    QPoint m_start_screen_pos;
    QPoint m_last_mouse_pos;
    
    // 临时存储：点击了但还没确定是否要选中的项目
    std::shared_ptr<eda::graphics::VIEW_ITEM> m_clicked_unselected_item = nullptr;
    // 内部单位表示的选择框
    RECT_BOX m_selection_box;
    bool     m_left_to_right;

    
};

#endif // SELECT_ACTION_H