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
// #include <items/view_item.h>
#include "../schematic/items/view_item.h"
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
// selection_manager.h 建议修改
class SELECTION_MANAGER {
public:
    // --- 数据操作 ---
    void Clear();
    void Add(std::shared_ptr<VIEW_ITEM> item);
    void Remove(std::shared_ptr<VIEW_ITEM> item);
    bool IsSelected(std::shared_ptr<VIEW_ITEM> item) const;
    unsigned int Count() const { return m_selected_items.size();}

    // --- 纯查询接口 (输入为内部单位坐标) ---
    std::shared_ptr<VIEW_ITEM> QueryItemAt(const POINT2D& internal_pos) const;
    void QueryItemsInBox(const RECT_BOX& box, std::vector<std::shared_ptr<VIEW_ITEM>>& out, bool left_to_right) const;

    // 过滤逻辑保持不变
    bool IsTypeAllowed(int type) const;

    // selection_manager.h
public:
    // 返回 const 引用，供外部遍历使用
    const std::vector<std::weak_ptr<VIEW_ITEM>>& get_selected_items() const;
    
    void set_context(SCHEMATIC_CONTEXT *context);
private:
    std::vector<std::weak_ptr<VIEW_ITEM>> m_selected_items;
    // SELECTION_MASK m_mask;

    SCHEMATIC_CONTEXT *m_context;

    double     m_threshold = 1.0;
};
} // namespace eda::graphics

#endif // SELECTION_MANAGER_H