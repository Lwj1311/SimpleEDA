/*
 * view_item.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of the base VIEW_ITEM class for graphics items.
 *              Provides core functionality for selection, visibility, and rendering.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "view_item.h"

// #define NOMINMAX
#include <objbase.h>

namespace eda::graphics
{

    // ========== VIEW_ITEM 基类实现 ==========

    VIEW_ITEM::VIEW_ITEM(ITEM_TYPE type)
        : m_itemType(type)
    {
        m_uuid = generateUuid();
    }

    void VIEW_ITEM::setSelected(bool selected)
    {
        if (selected)
        {
            m_state |= ST_SELECTED;
        }
        else
        {
            m_state &= ~ST_SELECTED;
        }
    }

    void VIEW_ITEM::setHighlighted(bool highlighted)
    {
        if (highlighted)
        {
            m_state |= ST_HIGHLIGHT;
        }
        else
        {
            m_state &= ~ST_HIGHLIGHT;
        }
    }

    void VIEW_ITEM::setLocked(bool locked)
    {
        if (locked)
        {
            m_state |= ST_LOCKED;
        }
        else
        {
            m_state &= ~ST_LOCKED;
        }
    }

    void VIEW_ITEM::setVisible(bool visible)
    {
        if (visible)
        {
            m_state |= ST_VISIBLE;
        }
        else
        {
            m_state &= ~ST_VISIBLE;
        }
    }

    void VIEW_ITEM::rotate(REAL angle, const POINT2D &center)
    {
        // 绕指定点旋转
        ROTATION2D rotation(angle);
        VECTOR2D delta = m_position - center;
        delta = rotation * delta;
        m_position = center + delta;
    }

    void VIEW_ITEM::scale(REAL factor, const POINT2D &center)
    {
        // 绕指定点缩放
        VECTOR2D delta = m_position - center;
        delta *= factor;
        m_position = center + delta;
    }

    bool VIEW_ITEM::hitTest(const POINT2D &point, REAL threshold) const
    {
        // 默认实现：检查点是否在扩展后的 Bounding Box 内
        // 这可以保证旧代码的兼容性
        POINT2D min_pos = getBoundingBoxMin();
        POINT2D max_pos = getBoundingBoxMax();

        return (point.x() >= min_pos.x() - threshold &&
                point.x() <= max_pos.x() + threshold &&
                point.y() >= min_pos.y() - threshold &&
                point.y() <= max_pos.y() + threshold);
    }

    std::vector<PROPERTY_ENTRY> VIEW_ITEM::getProperties()
    {
        std::vector<PROPERTY_ENTRY> props;

        // --- 身份/基础信息 ---
        props.push_back({"基础信息", "UUID", QString::fromStdString(getKkidString()), PROP_TYPE::READ_ONLY, nullptr});
        
        props.push_back({"基础信息", "可见性", isVisible(), PROP_TYPE::BOOLEAN,
                         [this](QVariant v)
                         { setVisible(v.toBool()); }});

        // // --- 样式属性 ---
        // props.push_back({"样式属性", "线宽", (double)m_lineWidth, PROP_TYPE::NUMBER,
        //                  [this](QVariant v)
        //                  { setLineWidth(v.toDouble()); }});

        // props.push_back({"样式属性", "描边颜色", m_strokeColor, PROP_TYPE::COLOR,
        //                  [this](QVariant v)
        //                  { setStrokeColor(v.toUInt()); }});

        // props.push_back({"样式属性", "填充颜色", m_fillColor, PROP_TYPE::COLOR,
        //                  [this](QVariant v)
        //                  { setFillColor(v.toUInt()); }});

        return props;
    }

    KKID VIEW_ITEM::generateUuid()
    {

        GUID guid;
        CoCreateGuid(&guid); // 生成原生 GUID
        KKID id;
        std::memcpy(&id, &guid, 16);
        return id;
    }

} // namespace eda::graphics
