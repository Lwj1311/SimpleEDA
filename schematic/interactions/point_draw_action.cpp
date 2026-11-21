#include "../items/point_view_item.h"

#include "point_draw_action.h"
#include "../tool_manager.h"
#include "../schematic_context.h"
#include "log/log_manager.h"
#include <QGuiApplication>
#include <QCursor>
#include "../view/units.h"

// extern POINT2D getInternalPos(QMouseEvent *event, SCHEMATIC_CONTEXT *ctx);

void POINT_DRAW_ACTION::onActivate(SCHEMATIC_CONTEXT* ctx) {
    LOG_INFO("Point Tool Activated");
    // 可以在这里改变光标，例如十字线
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
}

void POINT_DRAW_ACTION::onDeactivate(SCHEMATIC_CONTEXT* ctx) {
    LOG_INFO("Point Tool Deactivated");
    // 恢复光标
    QGuiApplication::restoreOverrideCursor();
}

void POINT_DRAW_ACTION::onMousePress(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    if (event->button() == Qt::LeftButton) {
        // 1. 获取内部坐标（利用基类封装的转换函数）
        // POINT2D internal_pos = getInternalPos(event, ctx);
        POINT2D internal_pos = ctx->get_internal_pos_from_screen_pos(event->pos(), true);

        // 2. 创建点图元并设置属性
        auto point = std::make_shared<eda::graphics::POINT_VIEW_ITEM>();
        point->setPosition(internal_pos);

        // 3. 设置样式（建议以后将这些样式通过配置管理）
        // eda::graphics::POINT_SHAPE_DATA POINT_SHAPE;
        // POINT_SHAPE.color = COLOR4D(0.3, 0.8, 0.2, 1.0); // 绿色
        // POINT_SHAPE.size = 2.0;
        // POINT_SHAPE.shape = eda::graphics::POINT_SHAPE::Circle;
        // point->setPointStyle(POINT_SHAPE);

        // 4. 插入场景并更新
        ctx->insert_items_to_scene(point);
        ctx->update_status_message(QString("draw point (%1  ,  %2)")
                                            .arg( Units::internal_to_mm(point->getPosition().x()), 0, 'f', 2 )
                                            .arg( Units::internal_to_mm(point->getPosition().y()), 0, 'f', 2 )
                                    );
        ctx->update_canvas();
        
        LOG_INFO("Point placed at: " + std::to_string(internal_pos.x()) + ", " + std::to_string(internal_pos.y()));
    }
}

void POINT_DRAW_ACTION::onMouseMove(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    // 点绘制通常不需要在 Move 中做任何事
}

void POINT_DRAW_ACTION::onMouseRelease(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    // 逻辑已经在 Press 中处理完毕
}

void POINT_DRAW_ACTION::onKeyPress(QKeyEvent* event, SCHEMATIC_CONTEXT* ctx) {
    if (event->key() == Qt::Key_Escape) {
        LOG_INFO("ESC pressed, cancelling Point Tool");
        
        // 1. 恢复光标（如果在 onActivate 里改过的话）
        QGuiApplication::restoreOverrideCursor(); 
        
        // // 2. 通知 Manager 销毁自己
        // // 注意：这会导致当前对象在函数结束后变得不可访问，所以这是最后一步
        // TOOL_MANAGER::instance()->clear_current_action(); 

        TOOL_MANAGER::instance()->on_action_select_triggered();
        
        // 3. 刷新画布，确保 UI 反馈及时
        ctx->update_status_message("cancel draw points...");
        ctx->update_canvas();
    }
}
