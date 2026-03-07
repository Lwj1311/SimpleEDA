#include "line_draw_action.h"
#include "../schematic_context.h"
#include <QGuiApplication>
#include <QCursor>
#include "../view/schematic_scene.h"
#include "../view/units.h"
#include "../view/canvas.h"
// 辅助函数：将屏幕坐标转换为内部单位
POINT2D getInternalPos(QMouseEvent *event, SCHEMATIC_CONTEXT *ctx) {
    POINT2D screen_pos(event->pos().x(), ctx->get_canvas()->height() - event->pos().y());
    POINT2D world_pos = ctx->screen_to_world(screen_pos);
    return POINT2D(Units::mm_to_internal(world_pos.x()), Units::mm_to_internal(world_pos.y()));
}

void LINE_DRAW_ACTION::onActivate(SCHEMATIC_CONTEXT *ctx)
{
    // 激活时可以设置特殊光标
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
}

void LINE_DRAW_ACTION::onDeactivate(SCHEMATIC_CONTEXT *ctx)
{
    // 如果在绘图途中被强行切换工具，清理残留预览
    cancelDrawing(ctx);
    QGuiApplication::restoreOverrideCursor();
}

void LINE_DRAW_ACTION::onMousePress(QMouseEvent *event, SCHEMATIC_CONTEXT *ctx)
{
    if (event->button() == Qt::LeftButton)
    {
        m_is_drawing = true;
        m_start_pos = getInternalPos(event, ctx);

        // 创建直线图元
        m_line_item = std::make_shared<eda::graphics::LINE_VIEW_ITEM>();
        m_line_item->setLineEndpoints(m_start_pos, m_start_pos);
        m_line_item->setLineWidth(2.0);
        m_line_item->setStrokeColor(0xFF0000FF); // 红色预览

        ctx->insert_items_to_scene(m_line_item);
        ctx->update_canvas();
    }
}

void LINE_DRAW_ACTION::onMouseMove(QMouseEvent *event, SCHEMATIC_CONTEXT *ctx)
{
    if (m_is_drawing && m_line_item)
    {
        POINT2D current_pos = getInternalPos(event, ctx);
        m_line_item->setLineEndpoints(m_start_pos, current_pos);
        ctx->update_canvas();
    }
}

void LINE_DRAW_ACTION::onMouseRelease(QMouseEvent *event, SCHEMATIC_CONTEXT *ctx)
{
    if (event->button() == Qt::LeftButton && m_is_drawing)
    {
        m_is_drawing = false;
        m_line_item.reset(); // 释放局部指针，但图元已在 Scene 中
        ctx->update_canvas();
    }
}

void LINE_DRAW_ACTION::onKeyPress(QKeyEvent *event, SCHEMATIC_CONTEXT *ctx)
{
    if (event->key() == Qt::Key_Escape)
    {
        cancelDrawing(ctx);
        // 绘制取消后，通常 EDA 软件会切回选择模式
        // TOOL_MANAGER::instance()->switchToSelectMode();
    }
}

void LINE_DRAW_ACTION::cancelDrawing(SCHEMATIC_CONTEXT *ctx)
{
    if (m_is_drawing && m_line_item)
    {
        ctx->get_scene()->remove_item(m_line_item);
        m_line_item.reset();
        m_is_drawing = false;
        ctx->update_canvas();
    }
}
