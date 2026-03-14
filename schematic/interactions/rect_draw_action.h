#ifndef RECT_DRAW_ACTION_H
#define RECT_DRAW_ACTION_H

#include "base_action.h"
#include <core/core_basic_types.h>
#include <memory>

namespace eda::graphics {
    class RECT_VIEW_ITEM; // 假设定义的矩形项
}

class RECT_DRAW_ACTION : public BASE_ACTION {
public:
    void onActivate(SCHEMATIC_CONTEXT* ctx) override;
    void onDeactivate(SCHEMATIC_CONTEXT* ctx) override;

    void onMousePress(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) override;
    void onMouseMove(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) override;
    void onMouseRelease(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) override;
    void onKeyPress(QKeyEvent* event, SCHEMATIC_CONTEXT* ctx) override;

private:
    void cancelDrawing(SCHEMATIC_CONTEXT* ctx);

    std::shared_ptr<eda::graphics::RECT_VIEW_ITEM> m_rect_item;
    // bool m_is_drawing = false;
};

#endif