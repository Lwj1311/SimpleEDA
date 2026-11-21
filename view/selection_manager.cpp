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
namespace eda::graphics
{
    void SELECTION_MANAGER::set_context(SCHEMATIC_CONTEXT *context)
    {
        m_context = context;
    }

    void SELECTION_MANAGER::Clear()
    {
        for (auto &weak_item : m_selected_items)
        {
            if (auto item = weak_item.lock())
            {
                item->setSelected(false);
            }
        }
        m_selected_items.clear();
    }

    void SELECTION_MANAGER::Add(std::shared_ptr<VIEW_ITEM> item)
    {
        if (!item || IsSelected(item))
            return;

        item->setSelected(true);
        m_selected_items.push_back(item);
    }

    void SELECTION_MANAGER::Remove(std::shared_ptr<VIEW_ITEM> item)
    {
        if (!item)
            return;

        item->setSelected(false);
        auto it = std::remove_if(m_selected_items.begin(), m_selected_items.end(),
                                 [&item](const std::weak_ptr<VIEW_ITEM> &ptr)
                                 {
                                     return ptr.lock() == item;
                                 });
        m_selected_items.erase(it, m_selected_items.end());
    }

    bool SELECTION_MANAGER::IsSelected(std::shared_ptr<VIEW_ITEM> item) const
    {
        for (const auto &weak_ptr : m_selected_items)
        {
            if (weak_ptr.lock() == item)
                return true;
        }
        return false;
    }

    std::shared_ptr<VIEW_ITEM> SELECTION_MANAGER::QueryItemAt(const POINT2D &internal_pos) const
    {
        auto scene = m_context->get_scene(); // 假设你持有一个 context 指针
        if (!scene)
            return nullptr;

        // 1. 获取当前可见范围内的所有图元（或者是全图元，取决于你的 Scene 实现）
        std::vector<std::shared_ptr<VIEW_ITEM>> items;
        scene->query_visible_items(m_context->get_current_viewport_world(), items);

        // 2. 倒序遍历（先选排在最上面的图元）
        for (auto it = items.rbegin(); it != items.rend(); ++it)
        {
            auto &item = *it;
            if (!IsTypeAllowed(item->getType()))
                continue;

            // 这里 threshold 通常取 5~10 像素转换到内部单位的值，用于点选容错
            double threshold = Units::mm_to_internal(m_threshold);
            if (item->hitTest(internal_pos, threshold))
            {
                return item;
            }
        }
        return nullptr;
    }

    void SELECTION_MANAGER::QueryItemsInBox(const RECT_BOX &box, std::vector<std::shared_ptr<VIEW_ITEM>> &out, bool left_to_right) const
    {
        auto scene = m_context->get_scene();
        if (!scene)
            return;

        std::vector<std::shared_ptr<VIEW_ITEM>> all_items;
        scene->query_visible_items(m_context->get_current_viewport_world(), all_items);

        for (auto &item : all_items)
        {
            if (!IsTypeAllowed(item->getType()))
                continue;

            // 这里使用 BoundingBox 相交来判断是否在框内
            // 这里先实现最通用的：只要相交就加入
            if( left_to_right )
            {
                if (box.contains(item->getBoundingBox()))
                {
                    out.push_back(item);
                }
            }else
            {
                if( item->intersectsWithRect(box.min(), box.max()))
                {
                    out.push_back(item);
                }
            }

        }
    }

    bool SELECTION_MANAGER::IsTypeAllowed(int type) const
    {
        auto& mask = m_context->get_selection_mask();
        if (mask.all)
            return true;

        switch (type)
        {
        case TYPE_SYMBOL:
            return mask.symbol;
        case TYPE_WIRE:
            return mask.wire;
        case TYPE_PIN:
            return mask.pin;
        case TYPE_LABEL:
            return mask.label;
        case TYPE_TEXT:
            return mask.text;
        case TYPE_LINE:
        case TYPE_ARC:
        case TYPE_CIRCLE:
        case TYPE_RECTANGLE:
            return mask.graphic;
        default:
            return mask.other_items;
        }
    }

    // selection_manager.cpp
const std::vector<std::weak_ptr<VIEW_ITEM>>& SELECTION_MANAGER::get_selected_items() const {
    return m_selected_items;
}
} // namespace eda::graphics