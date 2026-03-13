#include "line_draw_action.h"
#include "../schematic_context.h"
#include <QGuiApplication>
#include <QCursor>
#include "../view/schematic_scene.h"
#include "../view/units.h"
#include "../view/canvas.h"
#include "../tool_manager.h"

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
        auto cur_pos = ctx->get_internal_pos_from_screen_pos(event->pos(), true);
        if( !m_line_item )
        {
            // 创建直线图元
            m_line_item = std::make_shared<eda::graphics::LINE_VIEW_ITEM>();
            m_line_item->setLineEndpoints(cur_pos, cur_pos);
            m_line_item->setLineWidth(2.0);
            m_line_item->setStrokeColor(0xFF0000FF); // 红色预览

            ctx->insert_items_to_scene(m_line_item);
            ctx->update_canvas();
        }else
        {
            if (m_line_item)
            {

                POINT2D current_pos = ctx->get_internal_pos_from_screen_pos(event->pos(), true);
                m_line_item->setEndPoint( current_pos); 
                
                ctx->update_status_message(QString("start point (%1 ,  %2)  to (%3 ,  %4)")
                                            .arg( Units::internal_to_mm(m_line_item->getStartPoint().x()), 0, 'f', 2 )
                                            .arg( Units::internal_to_mm(m_line_item->getStartPoint().y()), 0, 'f', 2 )
                                            .arg( Units::internal_to_mm(m_line_item->getEndPoint().x()), 0, 'f', 2 )
                                            .arg( Units::internal_to_mm(m_line_item->getEndPoint().y()), 0, 'f', 2 )
                                        );
                ctx->update_canvas();
                m_line_item.reset();
            }
        }
        
    }
}

void LINE_DRAW_ACTION::onMouseMove(QMouseEvent *event, SCHEMATIC_CONTEXT *ctx)
{
    if (m_line_item)
    {
        // POINT2D current_pos = getInternalPos(event, ctx);
        POINT2D current_pos = ctx->get_internal_pos_from_screen_pos(event->pos(), true);
        // m_line_item->setLineEndpoints(m_start_pos, current_pos);
        m_line_item->setEndPoint( current_pos);
        ctx->update_canvas();
    }
}

void LINE_DRAW_ACTION::onMouseRelease(QMouseEvent *event, SCHEMATIC_CONTEXT *ctx)
{
    if (event->button() == Qt::LeftButton)
    {
        auto cur_pos = ctx->get_internal_pos_from_screen_pos(event->pos(), true);
        if (!m_line_item)
        {
            // 创建直线图元
            m_line_item = std::make_shared<eda::graphics::LINE_VIEW_ITEM>();
            m_line_item->setLineEndpoints(cur_pos, cur_pos);
            m_line_item->setLineWidth(2.0);
            m_line_item->setStrokeColor(0xFF0000FF); // 红色预览

            ctx->insert_items_to_scene(m_line_item);
            ctx->update_canvas();
        }
    }
}

void LINE_DRAW_ACTION::onKeyPress(QKeyEvent *event, SCHEMATIC_CONTEXT *ctx)
{
    if (event->key() == Qt::Key_Escape)
    {
        cancelDrawing(ctx);
        TOOL_MANAGER::instance()->on_action_select_triggered();
        
        ctx->update_status_message("cancel draw lines...");
        ctx->update_canvas();
    }
}

void LINE_DRAW_ACTION::cancelDrawing(SCHEMATIC_CONTEXT *ctx)
{
    if ( m_line_item)
    {
        ctx->get_scene()->remove_item(m_line_item);
        m_line_item.reset();

        ctx->update_status_message("cancel drawing lines...");
        ctx->update_canvas();
    }
}
