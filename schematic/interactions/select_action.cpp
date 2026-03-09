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
#include "../dialogs/general_property_panel.h"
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

    auto prop_panel = ctx->get_prop_panel();

    // 2. 意图判断：如果是点在已选中的图元上，则是想“拖动”
    manager->set_selection_mask(mask);
    auto hit_items = manager->get_select_checked_items(screen_pos);

    if (!hit_items.empty()) 
    {
        m_is_dragging = true;
        m_last_mouse_pos = event->pos();
        ctx->get_canvas()->setCursor(Qt::SizeAllCursor);

        if(prop_panel)
        {
            prop_panel->setItem(hit_items.front());
        }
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

/*
void SELECT_ACTION::onMousePress(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    if (event->button() != Qt::LeftButton) return;

    POINT2D screen_pos(event->pos().x(), ctx->get_canvas()->height() - event->pos().y());
    auto manager = ctx->get_selection_manager();
    auto prop_panel = ctx->get_prop_panel();

    // 1. 查找鼠标点中了哪个图元
    auto hit_items = manager->get_items_at(screen_pos); // 这里的接口建议只查命中，不改状态

    if (!hit_items.empty()) {
        auto first_hit = hit_items.front().lock();
        
        // 2. 判断是否点击在已选中的物体上
        if (manager->is_selected(first_hit)) {
            // 情况 A: 准备拖动已选中的群体
            m_interaction_mode = InteractionMode::DRAGGING;
            ctx->get_canvas()->setCursor(Qt::SizeAllCursor);
        } else {
            // 情况 B: 点选新物体 (如果是单击，在 Release 里正式切换选中，但在 Press 里记录可能要点的对象)
            m_interaction_mode = InteractionMode::PICKING;
        }
        
        // 无论 A 还是 B，只要点到了东西，都更新属性面板预览
        if (prop_panel) prop_panel->setItem(first_hit);
    } 
    else {
        // 情况 C: 点在空白处，准备框选
        m_interaction_mode = InteractionMode::BOX_SELECTING;
        manager->start_box_select(screen_pos); 
    }

    m_last_mouse_pos = event->pos();
}

void SELECT_ACTION::onMouseMove(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    // 增加一个阈值判断，防止点击时轻微移动导致误触发拖拽
    if ((event->pos() - m_last_mouse_pos).manhattanLength() < 3) return;

    if (m_interaction_mode == InteractionMode::DRAGGING) {
        // ... 执行你原本的 internal_delta 计算和移动逻辑 ...
        ctx->update_canvas();
    } 
    else if (m_interaction_mode == InteractionMode::BOX_SELECTING) {
        // 更新框选预览线
        POINT2D screen_pos(event->pos().x(), ctx->get_canvas()->height() - event->pos().y());
        ctx->get_selection_manager()->update_box_select(screen_pos);
        ctx->update_canvas();
    }
    m_last_mouse_pos = event->pos();
}

void SELECT_ACTION::onMouseRelease(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    POINT2D screen_pos(event->pos().x(), ctx->get_canvas()->height() - event->pos().y());
    auto manager = ctx->get_selection_manager();

    if (m_interaction_mode == InteractionMode::PICKING) {
        // 单击行为：正式执行点选逻辑
        manager->handle_mouse_click(screen_pos, event->modifiers());
    } 
    else if (m_interaction_mode == InteractionMode::BOX_SELECTING) {
        // 框选结束：根据框内物体更新选择集
        manager->handle_box_select_release(screen_pos);
        
        // 框选结束后，属性面板通常显示最后入选的或清空
        auto& selected = manager->get_selected_items();
        if (ctx->get_prop_panel()) {
            ctx->get_prop_panel()->setItem(selected.empty() ? nullptr : selected.back().lock());
        }
    }

    m_interaction_mode = InteractionMode::NONE;
    ctx->get_canvas()->setCursor(Qt::ArrowCursor);
    ctx->update_canvas();
}


*/