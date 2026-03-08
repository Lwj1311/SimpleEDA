#include "select_action.h"
#include "../schematic_context.h"
#include "../view/selection_manager.h"
#include "../view/units.h"
#include <items/point_view_item.h>
#include <items/line_view_item.h>
#include <QCursor>
#include <QGuiApplication>
#include "../view/canvas.h"
#include <core/eda_defs.h>
void SELECT_ACTION::onActivate(SCHEMATIC_CONTEXT* ctx) {
    // 进入选择模式，恢复标准箭头光标
    QGuiApplication::restoreOverrideCursor(); 
}

void SELECT_ACTION::onDeactivate(SCHEMATIC_CONTEXT* ctx) {
    m_is_dragging = false;
}



void SELECT_ACTION::onMousePress(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    if (event->button() != Qt::LeftButton) return;

    // 1. 获取坐标（SELECTION_MANAGER 需要屏幕坐标来处理框选）
    POINT2D screen_pos(event->pos().x(), ctx->get_canvas()->height() - event->pos().y());
    auto manager = ctx->get_selection_manager();
    auto mask = ctx->get_selection_mask(); // 获取最新的过滤配置

    // 2. 意图判断：如果是点在已选中的图元上，则是想“拖动”
    manager->set_selection_mask(mask);
    auto hit_items = manager->get_select_checked_items(screen_pos);

    if (!hit_items.empty()) 
    {
        m_is_dragging = true;
        m_last_mouse_pos = event->pos();
        ctx->get_canvas()->setCursor(Qt::SizeAllCursor);
    } 
    else
    {
        m_is_dragging = false;
        manager->handle_mouse_press(screen_pos, event->button());
    }

}

void SELECT_ACTION::onMouseMove(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    POINT2D screen_pos(event->pos().x(), ctx->get_canvas()->height() - event->pos().y());
    auto manager = ctx->get_selection_manager();

    if (m_is_dragging) {
        // --- 逻辑 A: 执行图元拖拽移动 ---
        QPoint delta = event->pos() - m_last_mouse_pos;
        
        // 转换位移量到内部单位 (nm)
        POINT2D screen_delta(delta.x(), -delta.y());
        POINT2D world_delta = ctx->screen_to_world(screen_delta) - ctx->screen_to_world(POINT2D(0, 0));
        POINT2D internal_delta(Units::mm_to_internal(world_delta.x()), Units::mm_to_internal(world_delta.y()));

        auto& selected_items = manager->get_selected_items();
        for (auto& weak_item : selected_items) {
            if (auto item = weak_item.lock()) {
                // 根据类型移动坐标
                if (auto pt = std::dynamic_pointer_cast<eda::graphics::POINT_VIEW_ITEM>(item)) {
                    pt->setPosition(pt->getPosition() + internal_delta);
                }
                else if (auto ln = std::dynamic_pointer_cast<eda::graphics::LINE_VIEW_ITEM>(item)) {
                    ln->setLineEndpoints(ln->getStartPoint() + internal_delta, ln->getEndPoint() + internal_delta);
                }
            }
        }
        m_last_mouse_pos = event->pos();
        ctx->update_canvas();
    } 
    else if (manager->is_drawing_selection_box()) {
        // --- 逻辑 B: 让 Manager 更新选择框预览 ---
        manager->handle_mouse_move(screen_pos);
        ctx->update_canvas();
    }
}

void SELECT_ACTION::onMouseRelease(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    if (event->button() != Qt::LeftButton) return;

    POINT2D screen_pos(event->pos().x(), ctx->get_canvas()->height() - event->pos().y());
    auto manager = ctx->get_selection_manager();
    auto mask = ctx->get_selection_mask(); // 获取最新的过滤配置

    if (m_is_dragging) {
        m_is_dragging = false;
        ctx->get_canvas()->setCursor(Qt::ArrowCursor);
    } else {
        // 结束拉框选择，触发真正的选中查询
        manager->set_selection_mask(mask);
        manager->handle_mouse_release(screen_pos, event->button());
    }
    ctx->update_canvas();
}

void SELECT_ACTION::onKeyPress(QKeyEvent* event, SCHEMATIC_CONTEXT* ctx) {
    if (event->key() == Qt::Key_Escape) {
        // ESC 在选择模式下通常是清空选中
        ctx->get_selection_manager()->clear_selection();
        ctx->update_canvas();
    }
}