/*
 * wire_view_item.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of WIRE_VIEW_ITEM class for wire routing.
 *              Provides functionality for electrical wire geometry and connections.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "items/wire_view_item.h"
#include <cmath>
#include <algorithm>

namespace eda::graphics {

// ========== WIRE_VIEW_ITEM 实现 ==========

WIRE_VIEW_ITEM::WIRE_VIEW_ITEM()
    : VIEW_ITEM(TYPE_LINE) {
}

REAL WIRE_VIEW_ITEM::getTotalLength() const {
    REAL totalLength = 0.0;
    
    for (size_t i = 1; i < m_pathPoints.size(); ++i) {
        VECTOR2D delta = m_pathPoints[i] - m_pathPoints[i - 1];
        totalLength += delta.norm();
    }
    
    return totalLength;
}

POINT2D WIRE_VIEW_ITEM::getBoundingBoxMin() const {
    if (m_pathPoints.empty()) {
        return m_position;
    }
    
    REAL minX = m_pathPoints[0].x();
    REAL minY = m_pathPoints[0].y();
    
    for (const auto& point : m_pathPoints) {
        minX = std::min(minX, point.x());
        minY = std::min(minY, point.y());
    }
    
    return POINT2D(minX - m_lineWidth / 2.0, minY - m_lineWidth / 2.0);
}

POINT2D WIRE_VIEW_ITEM::getBoundingBoxMax() const {
    if (m_pathPoints.empty()) {
        return m_position;
    }
    
    REAL maxX = m_pathPoints[0].x();
    REAL maxY = m_pathPoints[0].y();
    
    for (const auto& point : m_pathPoints) {
        maxX = std::max(maxX, point.x());
        maxY = std::max(maxY, point.y());
    }
    
    return POINT2D(maxX + m_lineWidth / 2.0, maxY + m_lineWidth / 2.0);
}

void WIRE_VIEW_ITEM::draw(RENDERER& renderer) const {
    // 绘制导线路径
    for (size_t i = 1; i < m_pathPoints.size(); ++i) {
        // 绘制从 m_pathPoints[i-1] 到 m_pathPoints[i] 的线段
    }
}

bool WIRE_VIEW_ITEM::containsPoint(const POINT2D& point) const {
    // 检查点是否在导线路径附近
    for (size_t i = 1; i < m_pathPoints.size(); ++i) {
        POINT2D p1 = m_pathPoints[i - 1];
        POINT2D p2 = m_pathPoints[i];
        
        VECTOR2D lineVec = p2 - p1;
        VECTOR2D pointVec = point - p1;
        
        REAL lineLen = lineVec.norm();
        if (lineLen < 1e-6) {
            if ((pointVec.norm()) <= m_lineWidth / 2.0) {
                return true;
            }
            continue;
        }
        
        REAL t = pointVec.dot(lineVec) / (lineLen * lineLen);
        t = std::max(0.0, std::min(1.0, t));
        
        POINT2D closestPoint = p1 + t * lineVec;
        REAL distance = (point - closestPoint).norm();
        
        if (distance <= m_lineWidth / 2.0) {
            return true;
        }
    }
    
    return false;
}

bool WIRE_VIEW_ITEM::intersectsWithRect(const POINT2D& min, const POINT2D& max) const {
    // 检查导线路径是否与矩形相交
    POINT2D wireMin = getBoundingBoxMin();
    POINT2D wireMax = getBoundingBoxMax();
    
    return !(wireMax.x() < min.x() || wireMin.x() > max.x() ||
             wireMax.y() < min.y() || wireMin.y() > max.y());
}

void WIRE_VIEW_ITEM::rotate(REAL angle, const POINT2D& center) {
    VIEW_ITEM::rotate(angle, center);
    
    ROTATION2D rotation(angle);
    for (auto& point : m_pathPoints) {
        VECTOR2D delta = point - center;
        delta = rotation * delta;
        point = center + delta;
    }
}

void WIRE_VIEW_ITEM::scale(REAL factor, const POINT2D& center) {
    VIEW_ITEM::scale(factor, center);
    
    for (auto& point : m_pathPoints) {
        VECTOR2D delta = point - center;
        delta *= factor;
        point = center + delta;
    }
}

} // namespace eda::graphics
