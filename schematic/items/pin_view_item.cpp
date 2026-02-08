/*
 * pin_view_item.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of PIN_VIEW_ITEM class for pin rendering.
 *              Provides functionality for electronic pin geometry and properties.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "items/pin_view_item.h"
#include <cmath>

namespace eda::graphics {

// ========== PIN_VIEW_ITEM 实现 ==========

PIN_VIEW_ITEM::PIN_VIEW_ITEM()
    : VIEW_ITEM(TYPE_PIN) {
}

POINT2D PIN_VIEW_ITEM::getBoundingBoxMin() const {
    REAL halfSize = m_pinSize / 2.0;
    return POINT2D(m_position.x() - halfSize, m_position.y() - halfSize);
}

POINT2D PIN_VIEW_ITEM::getBoundingBoxMax() const {
    REAL halfSize = m_pinSize / 2.0;
    return POINT2D(m_position.x() + halfSize, m_position.y() + halfSize);
}

void PIN_VIEW_ITEM::draw(RENDERER& renderer) const {
    // 根据引脚形状绘制
    switch (m_pinShape) {
        case PinShape::CIRCLE:
            // 绘制圆形引脚
            break;
        case PinShape::SQUARE:
            // 绘制方形引脚
            break;
        case PinShape::DIAMOND:
            // 绘制菱形引脚
            break;
        case PinShape::TRIANGLE:
            // 绘制三角形引脚
            break;
        default:
            break;
    }
}

bool PIN_VIEW_ITEM::containsPoint(const POINT2D& point) const {
    // 判断点是否在引脚范围内
    VECTOR2D delta = point - m_position;
    REAL distance = delta.norm();
    
    switch (m_pinShape) {
        case PinShape::CIRCLE:
            return distance <= m_pinSize / 2.0;
        case PinShape::SQUARE:
        case PinShape::DIAMOND:
        case PinShape::TRIANGLE: {
            REAL halfSize = m_pinSize / 2.0;
            return point.x() >= m_position.x() - halfSize &&
                   point.x() <= m_position.x() + halfSize &&
                   point.y() >= m_position.y() - halfSize &&
                   point.y() <= m_position.y() + halfSize;
        }
        default:
            return false;
    }
}

bool PIN_VIEW_ITEM::intersectsWithRect(const POINT2D& min, const POINT2D& max) const {
    // 判断引脚是否与矩形相交
    POINT2D pinMin = getBoundingBoxMin();
    POINT2D pinMax = getBoundingBoxMax();
    
    return !(pinMax.x() < min.x() || pinMin.x() > max.x() ||
             pinMax.y() < min.y() || pinMin.y() > max.y());
}

} // namespace eda::graphics
