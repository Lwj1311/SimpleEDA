/*
 * selection_manager.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-14
 * Email: lweijian210@gmail.com
 *
 * Description: SelectionManager class for handling item selection in SimpleEDA's view layer.
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef SELECTION_MANAGER_H
#define SELECTION_MANAGER_H

#include <vector>
#include <memory>
#include <core/core_basic_types.h>
#include <items/view_item.h>
#include <QMouseEvent>
#include "units.h"
#include <selection_mask.h>

class SCHEMATIC_CONTEXT;
class CANVAS_SHOW;

namespace eda::graphics {
/**
 * @brief 选择管理器类
 * 用于管理画布中的图元选择，处理鼠标事件，实现选中功能
 */
class SELECTION_MANAGER {
public:
    explicit SELECTION_MANAGER();
    virtual ~SELECTION_MANAGER() = default;

    // ===== 初始化 =====
    // void set_canvas(CANVAS_SHOW* canvas);
    void set_context(SCHEMATIC_CONTEXT* context);

    // ===== 选择管理 =====
    // 清除所有选中
    void clear_selection();

    // 添加到选中
    void add_to_selection(std::shared_ptr<VIEW_ITEM> item);

    // 从选中移除
    void remove_from_selection(std::shared_ptr<VIEW_ITEM> item);

    // 切换选中状态
    void toggle_selection(std::shared_ptr<VIEW_ITEM> item);

    // 获取选中的图元列表
    const std::vector<std::weak_ptr<VIEW_ITEM>>& get_selected_items() const;

    // 检查图元是否被选中
    bool is_selected(std::shared_ptr<VIEW_ITEM> item) const;

    // ===== 鼠标事件处理 =====
    // 处理鼠标按下事件
    bool handle_mouse_press(const POINT2D& mouse_pos, Qt::MouseButton button);

    // 处理鼠标移动事件
    bool handle_mouse_move(const POINT2D& mouse_pos);

    // 处理鼠标释放事件
    bool handle_mouse_release(const POINT2D& mouse_pos, Qt::MouseButton button, const SELECTION_MASK& mask);

    // ===== 选择框 =====
    // 开始绘制选择框
    void start_selection_box(const POINT2D& start_pos);

    // 更新选择框
    void update_selection_box(const POINT2D& current_pos);

    // 结束绘制选择框并选择框内的图元
    void end_selection_box(const POINT2D& end_pos, const SELECTION_MASK& mask);

    // 取消选择框
    void cancel_selection_box();

    // 检查是否正在绘制选择框
    bool is_drawing_selection_box() const;

    // 获取选择框
    const RECT_BOX& get_selection_box() const;

    // 根据外部mm坐标，判断是否选中
    std::vector<std::weak_ptr<VIEW_ITEM>> get_select_checked_items(const POINT2D& mouse_pos,const SELECTION_MASK& mask) const;

    bool is_item_type_allowed(int type, const SELECTION_MASK& mask) const;

private:
    // ===== 私有方法 =====
    // 选择单个图元
    std::weak_ptr<VIEW_ITEM> select_single_item_internal(const POINT2D& internal_pos, const SELECTION_MASK& mask) const;

    // 选择框内的所有图元
    void select_items_in_box(const RECT_BOX& box);

    // ===== 私有成员 =====
    // 画布
    // CANVAS_SHOW* m_canvas = nullptr;

    // 示意图上下文
    SCHEMATIC_CONTEXT* m_context = nullptr;

    // 选中的图元列表
    std::vector<std::weak_ptr<VIEW_ITEM>> m_selected_items;

    // 选择框状态
    bool m_is_drawing_selection_box = false;
    POINT2D m_selection_box_start;
    POINT2D m_selection_box_end;
    RECT_BOX m_selection_box;

    // 选择阈值（像素）
    const double m_selection_threshold = 1.0 * Units::MM_TO_INTERNAL_UNIT;
};

} // namespace eda::graphics

#endif // SELECTION_MANAGER_H