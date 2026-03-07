/*
 * selection_manager.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-14
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of SelectionManager class for handling item selection in SimpleEDA's view layer.
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "selection_manager.h"
#include "canvas.h"
#include "../schematic/schematic_context.h"
#include "schematic_scene.h"
#include "view_manager.h"

#include "log/log_manager.h"
namespace eda::graphics {

SELECTION_MANAGER::SELECTION_MANAGER() {
}

void SELECTION_MANAGER::set_context(SCHEMATIC_CONTEXT* context) {
    m_context = context;
}

// ===== 选择管理 =====
void SELECTION_MANAGER::clear_selection() {
    // 清除所有选中图元的选中状态
    for (std::weak_ptr<VIEW_ITEM> item : m_selected_items) {
        if (auto shared_item = item.lock()) {
            shared_item->setSelected(false);
        }
    }
    m_selected_items.clear();
}

void SELECTION_MANAGER::add_to_selection(std::shared_ptr<VIEW_ITEM> item) {

    if (!m_context) {
        return;
    }

    if (!item || is_selected(item)) {
        return;
    }
    item->setSelected(true);
    m_selected_items.push_back(item);
}

void SELECTION_MANAGER::remove_from_selection(std::shared_ptr<VIEW_ITEM> item) {
    if (!item || !is_selected(item)) {
        return;
    }
    item->setSelected(false);
    // 使用弱引用查找并删除
    auto it = std::find_if(m_selected_items.begin(), m_selected_items.end(),
                           [item](const std::weak_ptr<VIEW_ITEM>& weak) {
                               return weak.lock() == item;
                           });
    if (it != m_selected_items.end()) {
        m_selected_items.erase(it);
    }
}

void SELECTION_MANAGER::toggle_selection(std::shared_ptr<VIEW_ITEM> item) {
    if (!item) {
        return;
    }
    if (is_selected(item)) {
        remove_from_selection(item);
    } else {
        add_to_selection(item);
    }
}

const std::vector<std::weak_ptr<VIEW_ITEM>>& SELECTION_MANAGER::get_selected_items() const {
    return m_selected_items;
}

bool SELECTION_MANAGER::is_selected(std::shared_ptr<VIEW_ITEM> item) const {
    if (!item) {
        return false;
    }
    for (const auto& weak_item : m_selected_items) {
        if (auto shared_item = weak_item.lock()) {
            if (shared_item == item) {
                return true;
            }
        }
    }
    return false;
}

// ===== 鼠标事件处理 =====
bool SELECTION_MANAGER::handle_mouse_press(const POINT2D& mouse_pos, Qt::MouseButton button) {
    if (button == Qt::LeftButton) {
        // 开始绘制选择框
        start_selection_box(mouse_pos);
        return true;
    }
    return false;
}

bool SELECTION_MANAGER::handle_mouse_move(const POINT2D& mouse_pos) {
    if (m_is_drawing_selection_box) {
        // 更新选择框
        LOG_INFO("update_selection_box mouse_pos : {:.2f} {:.2f}", mouse_pos.x(), mouse_pos.y());
        update_selection_box(mouse_pos);
        return true;
    }
    return false;
}

bool SELECTION_MANAGER::handle_mouse_release(const POINT2D& mouse_pos, Qt::MouseButton button) 
{
    LOG_INFO(QString("handle_mouse_release mouse_pos : (%1, %2)")
                 .arg(mouse_pos.x())
                 .arg(mouse_pos.y())
                 .toStdString());
    if (button == Qt::LeftButton && m_is_drawing_selection_box) {
        // 结束绘制选择框并选择框内的图元
        end_selection_box(mouse_pos);
        return true;
    }
    return false;
}

// ===== 选择框 =====
void SELECTION_MANAGER::start_selection_box(const POINT2D& start_pos) {
    m_is_drawing_selection_box = true;
    m_selection_box.setEmpty();
    m_selection_box_start = start_pos;
    m_selection_box_end = start_pos;

}

void SELECTION_MANAGER::update_selection_box(const POINT2D& current_pos) {
    if (!m_is_drawing_selection_box || !m_context) {
        return;
    }
    
    // 获取视图管理器，用于坐标转换
    eda::graphics::VIEW_MANAGER* view_manager = m_context->get_view_manager();
    if (!view_manager) {
        return;
    }
    
    m_selection_box_end = current_pos;
    
    // 将屏幕坐标转换为世界坐标
    POINT2D world_start = view_manager->screen_to_world(m_selection_box_start);
    POINT2D world_current = view_manager->screen_to_world(current_pos);
    
    // 将世界坐标转换为内部坐标（假设世界坐标是毫米）
    POINT2D internal_start(world_start.x() * Units::MM_TO_INTERNAL_UNIT, world_start.y() * Units::MM_TO_INTERNAL_UNIT);
    POINT2D internal_current(world_current.x() * Units::MM_TO_INTERNAL_UNIT, world_current.y() * Units::MM_TO_INTERNAL_UNIT);
    
    m_selection_box.extend(internal_start);
    m_selection_box.extend(internal_current);
}

void SELECTION_MANAGER::end_selection_box(const POINT2D& end_pos) {
    if (!m_is_drawing_selection_box || !m_context) {
        return;
    }
    
    // 获取视图管理器，用于坐标转换
    eda::graphics::VIEW_MANAGER* view_manager = m_context->get_view_manager();
    if (!view_manager) {
        m_is_drawing_selection_box = false;
        return;
    }
    
    m_is_drawing_selection_box = false;
    m_selection_box_end = end_pos;
    
    // 将屏幕坐标转换为世界坐标
    POINT2D world_start = view_manager->screen_to_world(m_selection_box_start);
    POINT2D world_end = view_manager->screen_to_world(end_pos);
    
    // 将世界坐标转换为内部坐标（假设世界坐标是毫米）
    POINT2D internal_start(world_start.x() * Units::MM_TO_INTERNAL_UNIT, world_start.y() * Units::MM_TO_INTERNAL_UNIT);
    POINT2D internal_end(world_end.x() * Units::MM_TO_INTERNAL_UNIT, world_end.y() * Units::MM_TO_INTERNAL_UNIT);
    
    m_selection_box.extend(internal_start);
    m_selection_box.extend(internal_end);
    
    // 检查选择框是否足够大，如果很小则选择单个图元
    double box_width = m_selection_box.max().x() - m_selection_box.min().x();
    double box_height = m_selection_box.max().y() - m_selection_box.min().y();
    if (box_width < m_selection_threshold && box_height < m_selection_threshold) {
        // 选择单个图元
        auto selected_item_ptr = select_single_item_internal(internal_start);
        if (selected_item_ptr.lock()) {
            // 清除之前的选择
            clear_selection();
            // 添加新选择
            add_to_selection(selected_item_ptr.lock());
        } else {
            // 如果没有选择到图元，清除之前的选择
            clear_selection();
        }
    } else {
        // 选择框内的所有图元
        // 清除之前的选择
        clear_selection();
        // 选择框内的所有图元
        select_items_in_box(m_selection_box);
    }
}

void SELECTION_MANAGER::cancel_selection_box() {
    m_is_drawing_selection_box = false;
    m_selection_box = RECT_BOX();
}

bool SELECTION_MANAGER::is_drawing_selection_box() const {
    return m_is_drawing_selection_box;
}

const RECT_BOX& SELECTION_MANAGER::get_selection_box() const {
    return m_selection_box;
}

std::vector<std::weak_ptr<VIEW_ITEM>> SELECTION_MANAGER::get_select_checked_items(const POINT2D& mouse_pos) const
{
    POINT2D world_delta = m_context->screen_to_world(mouse_pos);
    POINT2D internal_pos(world_delta.x() * Units::MM_TO_INTERNAL_UNIT, world_delta.y() * Units::MM_TO_INTERNAL_UNIT);
    std::vector<std::weak_ptr<VIEW_ITEM>>  checked_items;
    for (auto weak_item : m_selected_items) 
      {
        auto item = weak_item.lock();
        if ( !item ) {
            continue;
        }
        
        // 获取图元的边界框
        POINT2D min_pos = item->getBoundingBoxMin();
        POINT2D max_pos = item->getBoundingBoxMax();
        RECT_BOX item_box;
        item_box.min() = min_pos;
        item_box.max() = max_pos;
        
        // 扩展边界框，增加选择阈值
        double threshold = m_selection_threshold;
        item_box.min().x() -= threshold;
        item_box.min().y() -= threshold;
        item_box.max().x() += threshold;
        item_box.max().y() += threshold;
        
        // 检查内部坐标是否在边界框内
        if (item_box.contains(internal_pos)) {
            checked_items.push_back(weak_item);
        }
    }
    return checked_items;
}

// ===== 私有方法 =====
std::weak_ptr<VIEW_ITEM> SELECTION_MANAGER::select_single_item_internal(const POINT2D& internal_pos) const 
{
    if (!m_context) {
        return {};
    }
    
    // 获取场景
    eda::core::SCHEMATIC_SCENE* scene = m_context->get_scene();
    if (!scene) {
        return {};
    }
    
    // 获取视口
    RECT_BOX viewport = m_context->get_current_viewport_world();
    
    // 查询视口内的所有图元
    std::vector<std::shared_ptr<VIEW_ITEM>> items;
    scene->query_visible_items(viewport, items);
    
    // 检查每个图元是否被点击
    for (std::shared_ptr<VIEW_ITEM> item : items) {
        if (!item) {
            continue;
        }
        
        // 获取图元的边界框
        POINT2D min_pos = item->getBoundingBoxMin();
        POINT2D max_pos = item->getBoundingBoxMax();
        RECT_BOX item_box;
        item_box.min() = min_pos;
        item_box.max() = max_pos;
        
        // 扩展边界框，增加选择阈值
        double threshold = m_selection_threshold;
        item_box.min().x() -= threshold;
        item_box.min().y() -= threshold;
        item_box.max().x() += threshold;
        item_box.max().y() += threshold;
        
        // 检查内部坐标是否在边界框内
        if (item_box.contains(internal_pos)) {
            return item;
        }
    }
    
    return {};
}

void SELECTION_MANAGER::select_items_in_box(const RECT_BOX& box) {
    if (!m_context) {
        return;
    }
    // 获取场景
    eda::core::SCHEMATIC_SCENE* scene = m_context->get_scene();
    if (!scene) {
        return;
    }
    // 查询视口内的所有图元
    std::vector<std::shared_ptr<VIEW_ITEM>> items;
    scene->query_visible_items(box, items);
    // 选择所有图元
    for (std::shared_ptr<VIEW_ITEM> item : items) {
        if (item) {
            add_to_selection(item);
        }
    }
}

} // namespace eda::graphics