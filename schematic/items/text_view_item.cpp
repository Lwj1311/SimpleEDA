/*
 * text_view_item.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of TEXT_VIEW_ITEM class for text rendering.
 *              Provides functionality for text geometry and rendering.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "items/text_view_item.h"

namespace eda::graphics {

// ========== TEXT_VIEW_ITEM 实现 ==========

TEXT_VIEW_ITEM::TEXT_VIEW_ITEM()
    : VIEW_ITEM(TYPE_TEXT) {
}

POINT2D TEXT_VIEW_ITEM::getBoundingBoxMin() const {
    // 简化实现：基于文本大小和位置估算边界框
    REAL width = m_text.length() * m_fontSize * 0.5;
    REAL height = m_fontSize;
    
    REAL minX = m_position.x();
    REAL minY = m_position.y();
    
    if (m_hAlign == HAlign::CENTER) {
        minX -= width / 2.0;
    } else if (m_hAlign == HAlign::RIGHT) {
        minX -= width;
    }
    
    if (m_vAlign == VAlign::MIDDLE) {
        minY -= height / 2.0;
    } else if (m_vAlign == VAlign::BOTTOM) {
        minY -= height;
    }
    
    return POINT2D(minX, minY);
}

POINT2D TEXT_VIEW_ITEM::getBoundingBoxMax() const {
    // 简化实现：基于文本大小和位置估算边界框
    REAL width = m_text.length() * m_fontSize * 0.5;
    REAL height = m_fontSize;
    
    REAL maxX = m_position.x();
    REAL maxY = m_position.y();
    
    if (m_hAlign == HAlign::CENTER) {
        maxX += width / 2.0;
    } else if (m_hAlign == HAlign::LEFT) {
        maxX += width;
    }
    
    if (m_vAlign == VAlign::MIDDLE) {
        maxY += height / 2.0;
    } else if (m_vAlign == VAlign::TOP) {
        maxY += height;
    }
    
    return POINT2D(maxX, maxY);
}

void TEXT_VIEW_ITEM::draw(RENDERER& renderer) const {
    // 绘制文本
    // 此处为占位符，实际实现需要依赖渲染系统
}

bool TEXT_VIEW_ITEM::containsPoint(const POINT2D& point) const {
    // 判断点是否在文本的边界框内
    POINT2D min = getBoundingBoxMin();
    POINT2D max = getBoundingBoxMax();
    
    return point.x() >= min.x() && point.x() <= max.x() &&
           point.y() >= min.y() && point.y() <= max.y();
}

bool TEXT_VIEW_ITEM::intersectsWithRect(const POINT2D& min, const POINT2D& max) const {
    // 判断文本边界框是否与矩形相交
    POINT2D textMin = getBoundingBoxMin();
    POINT2D textMax = getBoundingBoxMax();
    
    return !(textMax.x() < min.x() || textMin.x() > max.x() ||
             textMax.y() < min.y() || textMin.y() > max.y());
}

void TEXT_VIEW_ITEM::rotate(REAL angle, const POINT2D& center) {
    VIEW_ITEM::rotate(angle, center);
    m_rotationAngle += angle;
}

void TEXT_VIEW_ITEM::scale(REAL factor, const POINT2D& center) {
    VIEW_ITEM::scale(factor, center);
    m_fontSize *= factor;
}

} // namespace eda::graphics
