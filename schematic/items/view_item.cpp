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

#include "items/view_item.h"

namespace eda::graphics {

// ========== VIEW_ITEM 基类实现 ==========

VIEW_ITEM::VIEW_ITEM(ITEM_TYPE type)
    : m_itemType(type) {
}

void VIEW_ITEM::setSelected(bool selected) {
    if (selected) {
        m_state |= ST_SELECTED;
    } else {
        m_state &= ~ST_SELECTED;
    }
}

void VIEW_ITEM::setHighlighted(bool highlighted) {
    if (highlighted) {
        m_state |= ST_HIGHLIGHT;
    } else {
        m_state &= ~ST_HIGHLIGHT;
    }
}

void VIEW_ITEM::setLocked(bool locked) {
    if (locked) {
        m_state |= ST_LOCKED;
    } else {
        m_state &= ~ST_LOCKED;
    }
}

void VIEW_ITEM::setVisible(bool visible) {
    if (visible) {
        m_state |= ST_VISIBLE;
    } else {
        m_state &= ~ST_VISIBLE;
    }
}

void VIEW_ITEM::rotate(REAL angle, const POINT2D& center) {
    // 绕指定点旋转
    ROTATION2D rotation(angle);
    VECTOR2D delta = m_position - center;
    delta = rotation * delta;
    m_position = center + delta;
}

void VIEW_ITEM::scale(REAL factor, const POINT2D& center) {
    // 绕指定点缩放
    VECTOR2D delta = m_position - center;
    delta *= factor;
    m_position = center + delta;
}

bool VIEW_ITEM::hitTest(const POINT2D& point, REAL threshold) const {
    // 默认实现：检查点是否在扩展后的 Bounding Box 内
    // 这可以保证旧代码的兼容性
    POINT2D min_pos = getBoundingBoxMin();
    POINT2D max_pos = getBoundingBoxMax();
    
    return (point.x() >= min_pos.x() - threshold && 
            point.x() <= max_pos.x() + threshold &&
            point.y() >= min_pos.y() - threshold && 
            point.y() <= max_pos.y() + threshold);
}


} // namespace eda::graphics


