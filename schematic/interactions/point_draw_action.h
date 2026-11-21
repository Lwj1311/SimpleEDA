#ifndef POINT_DRAW_ACTION_H
#define POINT_DRAW_ACTION_H

#include "base_action.h"


class POINT_DRAW_ACTION : public BASE_ACTION {
public:
    POINT_DRAW_ACTION() = default;
    virtual ~POINT_DRAW_ACTION() = default;

    // 工具激活与取消
    void onActivate(SCHEMATIC_CONTEXT* ctx) override;
    void onDeactivate(SCHEMATIC_CONTEXT* ctx) override;

    // 核心逻辑：点击即创建
    void onMousePress(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) override;
    void onMouseMove(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) override;
    void onMouseRelease(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) override;

    // 按下 ESC 退出点绘制模式
    void onKeyPress(QKeyEvent* event, SCHEMATIC_CONTEXT* ctx) override;
};

#endif // POINT_DRAW_ACTION_H