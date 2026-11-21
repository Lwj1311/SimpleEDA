#ifndef BASE_ACTION_H
#define BASE_ACTION_H

#include <QMouseEvent>
#include <QKeyEvent>



class SCHEMATIC_CONTEXT;

class BASE_ACTION {
public:
    virtual ~BASE_ACTION() = default;

    // 当工具被激活（如点击按钮）时调用
    virtual void onActivate(SCHEMATIC_CONTEXT* ctx) {}
    
    // 当工具被取消（如切换工具或按ESC）时调用
    virtual void onDeactivate(SCHEMATIC_CONTEXT* ctx) {}

    // 鼠标核心事件
    virtual void onMousePress(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) = 0;
    virtual void onMouseMove(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) = 0;
    virtual void onMouseRelease(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) = 0;

    // 键盘事件（处理 ESC 取消）
    virtual void onKeyPress(QKeyEvent* event, SCHEMATIC_CONTEXT* ctx) {}
};

#endif