#include "select_action.h"
#include "../schematic_context.h"
#include "../view/selection_manager.h"
#include "../view/units.h"
#include "../items/view_item.h"
#include "../items/point_view_item.h"
#include "../items/line_view_item.h"
#include <QCursor>
#include <QGuiApplication>
#include "../view/canvas.h"
#include <core/eda_defs.h>
#include "../dialogs/general_property_panel.h"
#include <QGuiApplication>
#include <QStyleHints>


void SELECT_ACTION::onActivate(SCHEMATIC_CONTEXT* ctx) {
    QGuiApplication::restoreOverrideCursor();
    m_mode = InteractionMode::IDLE;
}

void SELECT_ACTION::onDeactivate(SCHEMATIC_CONTEXT* ctx) {
    m_mode = InteractionMode::IDLE;
    m_clicked_unselected_item = nullptr;
}

void SELECT_ACTION::onMousePress(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    if (event->button() != Qt::LeftButton) return;

    m_start_screen_pos = event->pos();
    m_last_mouse_pos = event->pos();
    
    // 1. 统一转换坐标到内部单位
    POINT2D internal_pos = ctx->get_internal_pos_from_screen_pos(event->pos(), true);
    auto manager = ctx->get_selection_manager();

    // 2. 命中测试：看看点到了什么
    auto hit_item = manager->QueryItemAt(internal_pos);

    if (hit_item) {
        if (manager->IsSelected(hit_item)) {
            // 情况 A: 点在已选中物体上 -> 准备整体拖动
            m_mode = InteractionMode::WAIT_DRAG;
        } else {
            // 情况 B: 点在未选中物体上 -> 暂存，如果没动就是单选，如果动了就是选它并拖拽
            m_clicked_unselected_item = hit_item;
            m_mode = InteractionMode::WAIT_DRAG;
        }
    } else {
        // 情况 C: 点在空白处 -> 开启框选模式
        m_mode = InteractionMode::BOX_SELECTING;
        m_selection_box.setEmpty();
        m_selection_box.extend(internal_pos);
    }
}

void SELECT_ACTION::onMouseMove(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    QPoint current_pos = event->pos();
    
    // 阈值判断：移动超过一定像素才认为不是单击
    int drag_threshold = QGuiApplication::styleHints()->startDragDistance();
    bool moved_enough = (current_pos - m_start_screen_pos).manhattanLength() > drag_threshold;

    switch (m_mode) {
        case InteractionMode::WAIT_DRAG:
            if (moved_enough) {
                // 转换状态：从“等待”进入“正式拖拽”
                if (m_clicked_unselected_item) {
                    // 如果之前点的是未选中的，现在正式选中它
                    ctx->get_selection_manager()->Clear();
                    ctx->get_selection_manager()->Add(m_clicked_unselected_item);
                    m_clicked_unselected_item = nullptr;
                }
                m_mode = InteractionMode::DRAGGING;
                ctx->get_canvas()->setCursor(Qt::SizeAllCursor);
            }
            break;

        case InteractionMode::DRAGGING:
            handleDragging(event, ctx);
            break;

        case InteractionMode::BOX_SELECTING:
            handleBoxSelecting(event, ctx);
            break;

        default:
            break;
    }
}

void SELECT_ACTION::onMouseRelease(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    if (event->button() != Qt::LeftButton) return;

    QPoint current_pos = event->pos();

    auto manager = ctx->get_selection_manager();

    if (m_mode == InteractionMode::WAIT_DRAG) {
        // 情况 1: 用户只是点了一下，没怎么动 -> 执行“单选”逻辑
        if (!(event->modifiers() & Qt::ControlModifier)) {
            manager->Clear(); // 非 Ctrl 下清除旧选择
        }

        POINT2D internal_pos = ctx->get_internal_pos_from_screen_pos(event->pos(), true);
        auto item = manager->QueryItemAt(internal_pos);
        if (item) manager->Add(item);
    } 
    else if (m_mode == InteractionMode::BOX_SELECTING) {
        // 情况 2: 框选结束 -> 查找框内物体
        if (!(event->modifiers() & Qt::ControlModifier)) {
            manager->Clear();
        }

         // 阈值判断：移动超过一定像素才认为不是单击
        int drag_threshold = QGuiApplication::styleHints()->startDragDistance();
        bool moved_enough = (current_pos - m_start_screen_pos).manhattanLength() > drag_threshold;

        if(moved_enough)
        {
            std::vector<std::shared_ptr<eda::graphics::VIEW_ITEM>> box_items;
            manager->QueryItemsInBox(m_selection_box, box_items , m_left_to_right);
            for (auto item : box_items) 
            {
                manager->Add(item);
            }
            
        }

        
    }

    // 重置
    m_mode = InteractionMode::IDLE;
    m_clicked_unselected_item = nullptr;
    ctx->get_canvas()->setCursor(Qt::ArrowCursor);

    //更新属性列表
    ctx->get_prop_panel()->setItems(manager->get_selected_items());
    //更新状态栏
    ctx->update_status_message(QString("selected items size : %1").arg(manager->Count()));
    ctx->update_canvas();
}

void SELECT_ACTION::handleDragging(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    POINT2D delta = calculateInternalDelta(m_last_mouse_pos, event->pos(), ctx);
    
    auto manager = ctx->get_selection_manager();
    for (auto& weak_ptr : manager->get_selected_items()) 
    {

        if (auto item = weak_ptr.lock())
        {
            item->Move(delta); // 虚函数调用，实现多态移动
        }
    }
    
    m_last_mouse_pos = event->pos();
    ctx->update_canvas();
}

void SELECT_ACTION::handleBoxSelecting(QMouseEvent* event, SCHEMATIC_CONTEXT* ctx) {
    POINT2D internal_pos = ctx->get_internal_pos_from_screen_pos(event->pos(), true);
    POINT2D start_internal = ctx->get_internal_pos_from_screen_pos(m_start_screen_pos, true);

    m_selection_box.setEmpty();
    m_selection_box.extend(start_internal);
    m_selection_box.extend(internal_pos);
    m_left_to_right = (start_internal.x() < internal_pos.x());
    
    ctx->update_canvas(); // 这里的重绘会让 Canvas 绘制预览框
}

POINT2D SELECT_ACTION::calculateInternalDelta(const QPoint& last, const QPoint& current, SCHEMATIC_CONTEXT* ctx) {
    // 将屏幕像素差转换为世界坐标差，再转为内部单位
    POINT2D p1 = ctx->get_internal_pos_from_screen_pos(last, true);
    POINT2D p2 = ctx->get_internal_pos_from_screen_pos(current, true);
    return p2 - p1;
}

void SELECT_ACTION::onKeyPress(QKeyEvent* event, SCHEMATIC_CONTEXT* ctx) {
    auto manager = ctx->get_selection_manager();

    // 1. 处理 ESC 键：多级退出逻辑
    if (event->key() == Qt::Key_Escape) {
        if (m_mode != InteractionMode::IDLE) {
            // 如果正在拖拽或框选，先取消当前动作，不清除选中集
            m_mode = InteractionMode::IDLE;
            m_clicked_unselected_item = nullptr;
            ctx->get_canvas()->setCursor(Qt::ArrowCursor);
            // 注意：如果是取消拖拽，通常需要一种机制回滚位置，这里简单处理为停止动作
        } else {
            // 如果处于空闲状态，则清空选择集
            manager->Clear();
        }
        ctx->update_status_message("press Key_Escape.");
        ctx->update_canvas();
        return;
    }

    // 2. 处理删除键 (Delete / Backspace)
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        auto& selected = manager->get_selected_items();
        if (!selected.empty()) {
            // 建议：调用 context 的删除接口，以便处理 Undo/Redo
            // ctx->delete_items(selected); 
            manager->Clear(); // 删除后清空选择列表
            ctx->update_canvas();
        }
        return;
    }

    // 3. 处理全选 (Ctrl + A)
    if (event->key() == Qt::Key_A && (event->modifiers() & Qt::ControlModifier)) {
        manager->Clear();
        // 这里的逻辑应该是从 Scene 获取所有允许类型的图元并 Add
        // std::vector<std::shared_ptr<VIEW_ITEM>> all_items;
        // ctx->get_scene()->get_all_items(all_items);
        // for(auto& item : all_items) { if(manager->IsTypeAllowed(item->getType())) manager->Add(item); }
        ctx->update_canvas();
        return;
    }

    // 4. 处理方向键微调 (Nudging)
    if (m_mode == InteractionMode::IDLE) {
        POINT2D nudge_delta(0, 0);
        double step = Units::mm_to_internal(0.1); // 默认微调步长 0.1mm

        switch (event->key()) {
            case Qt::Key_Up:    nudge_delta = POINT2D(0, step);  break;
            case Qt::Key_Down:  nudge_delta = POINT2D(0, -step); break;
            case Qt::Key_Left:  nudge_delta = POINT2D(-step, 0); break;
            case Qt::Key_Right: nudge_delta = POINT2D(step, 0);  break;
            default: return;
        }

        auto& selected = manager->get_selected_items();
        for (auto& weak_ptr : selected) {
            if (auto item = weak_ptr.lock()) {
                item->Move(nudge_delta);
            }
        }
        ctx->update_canvas();
    }
}