#ifndef SELECT_ACTION_H
#define SELECT_ACTION_H

#include "base_action.h"
#include <QPoint>
#include <selection_mask.h>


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
    bool m_is_dragging = false;       // 是否正在拖动图元

    QPoint m_last_mouse_pos;          // 记录Qt屏幕坐标用于计算位移差

    
};

#endif // SELECT_ACTION_H