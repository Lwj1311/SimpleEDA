#include "base_action.h"
#include "../items/line_view_item.h"

class LINE_DRAW_ACTION : public BASE_ACTION {
public:
    void onActivate(SCHEMATIC_CONTEXT* ctx) override;

    void onDeactivate(SCHEMATIC_CONTEXT* ctx) override;

    void onMousePress(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) override;

    void onMouseMove(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) override ;

    void onMouseRelease(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) override;

    void onKeyPress(QKeyEvent* event, SCHEMATIC_CONTEXT* ctx) override;

private:
    void cancelDrawing(SCHEMATIC_CONTEXT* ctx);

    std::shared_ptr<eda::graphics::LINE_VIEW_ITEM> m_line_item;
};