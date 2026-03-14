#include "rect_draw_action.h"
#include "../items/rect_view_item.h" 
#include "../schematic_context.h"
#include "../view/schematic_scene.h"
#include "../tool_manager.h"
#include <QMouseEvent>
#include <QKeyEvent>
#include <QGuiApplication>
#include <QCursor>

void RECT_DRAW_ACTION::onActivate(SCHEMATIC_CONTEXT* ctx) {
    // m_is_drawing = false;
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
    // m_rect_item.reset();
}

void RECT_DRAW_ACTION::onDeactivate(SCHEMATIC_CONTEXT* ctx) {
    QGuiApplication::restoreOverrideCursor();
}

void RECT_DRAW_ACTION::onMousePress(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    if (event->button() == Qt::LeftButton) 
    {
        // m_is_drawing = true;
        // 获取当前场景坐标（假设 ctx 提供了坐标映射）
        POINT2D internal_pos = ctx->get_internal_pos_from_screen_pos(event->pos(), true);
        if( !m_rect_item )
        {
            m_rect_item = std::make_shared<eda::graphics::RECT_VIEW_ITEM>();
            m_rect_item->setPosition(internal_pos);
            m_rect_item->setSize({0,0});
            ctx->insert_items_to_scene(m_rect_item);
        }
        else
        {
            auto w = internal_pos.x() - m_rect_item->getPosition().x();
            auto h = internal_pos.y() - m_rect_item->getPosition().y();
            m_rect_item->setSize({w, h});
            m_rect_item.reset();
        }
        
        ctx->update_canvas();
        // 将项添加到场景中预览
        
    } 
    else if (event->button() == Qt::RightButton) {
        cancelDrawing(ctx);
    }
}

void RECT_DRAW_ACTION::onMouseMove(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    if (m_rect_item) {
        POINT2D internal_pos = ctx->get_internal_pos_from_screen_pos(event->pos(), true);
        
        // 计算矩形的边界
        auto w = internal_pos.x() - m_rect_item->getPosition().x();
        auto h = internal_pos.y() - m_rect_item->getPosition().y();
        
        m_rect_item->setSize({w, h});
        
        // 更新面板信息（如果需要实时看坐标变化）
        // ctx->update_viewport_panel_message();
        ctx->update_canvas();
    }
}

void RECT_DRAW_ACTION::onMouseRelease(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) 
{

}

void RECT_DRAW_ACTION::onKeyPress(QKeyEvent* event, SCHEMATIC_CONTEXT* ctx) {
    if (event->key() == Qt::Key_Escape) {
        cancelDrawing(ctx);
    }
    ctx->update_canvas();
}

void RECT_DRAW_ACTION::cancelDrawing(SCHEMATIC_CONTEXT* ctx) {
    if (m_rect_item) {
        ctx->get_scene()->remove_item(m_rect_item);
        m_rect_item.reset();
    }

    TOOL_MANAGER::instance()->on_action_select_triggered();
    // m_is_drawing = false;
    ctx->update_status_message("cancel draw rectangles...");
}