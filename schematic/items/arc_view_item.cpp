/*
 * arc_view_item.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of ARC_VIEW_ITEM class for arc rendering.
 *              Provides functionality for arc geometry and hit detection.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "items/arc_view_item.h"
#include <cmath>

namespace eda::graphics {

// ========== ARC_VIEW_ITEM 实现 ==========

ARC_VIEW_ITEM::ARC_VIEW_ITEM()
    : VIEW_ITEM(TYPE_ARC) {
}

void ARC_VIEW_ITEM::setArc(const POINT2D& center, REAL radius, REAL startAngle, REAL endAngle) {
    m_center = center;
    m_radius = std::max(0.0, radius);
    m_startAngle = startAngle;
    m_endAngle = endAngle;
    m_position = center;
}

POINT2D ARC_VIEW_ITEM::getBoundingBoxMin() const {
    REAL minX = m_center.x() - m_radius - m_lineWidth / 2.0;
    REAL minY = m_center.y() - m_radius - m_lineWidth / 2.0;
    
    // 考虑圆弧的角度范围
    if (m_startAngle <= 0 && m_endAngle >= 0) {
        minX = m_center.x();
    }
    if (m_startAngle <= PI / 2.0 && m_endAngle >= PI / 2.0) {
        minY = m_center.y();
    }
    
    return POINT2D(minX, minY);
}

POINT2D ARC_VIEW_ITEM::getBoundingBoxMax() const {
    REAL maxX = m_center.x() + m_radius + m_lineWidth / 2.0;
    REAL maxY = m_center.y() + m_radius + m_lineWidth / 2.0;
    
    // 考虑圆弧的角度范围
    if (m_startAngle <= PI && m_endAngle >= PI) {
        maxX = m_center.x();
    }
    if (m_startAngle <= 3.0 * PI / 2.0 && m_endAngle >= 3.0 * PI / 2.0) {
        maxY = m_center.y();
    }
    
    return POINT2D(maxX, maxY);
}

void ARC_VIEW_ITEM::draw(RENDERER& renderer) const {
    // 绘制圆弧
    // 此处为占位符，实际实现需要依赖渲染系统
}

bool ARC_VIEW_ITEM::containsPoint(const POINT2D& point) const {
    // 判断点是否在圆弧上（考虑线宽和角度范围）
    VECTOR2D delta = point - m_center;
    REAL distance = delta.norm();
    
    // 检查距离是否在圆周附近
    REAL lowerBound = m_radius - m_lineWidth / 2.0;
    REAL upperBound = m_radius + m_lineWidth / 2.0;
    
    if (distance < lowerBound || distance > upperBound) {
        return false;
    }
    
    // 检查角度是否在范围内
    REAL angle = std::atan2(delta.y(), delta.x());
    if (angle < 0) angle += 2.0 * PI;
    
    REAL startAngle = m_startAngle;
    REAL endAngle = m_endAngle;
    if (startAngle < 0) startAngle += 2.0 * PI;
    if (endAngle < 0) endAngle += 2.0 * PI;
    
    if (startAngle <= endAngle) {
        return angle >= startAngle && angle <= endAngle;
    } else {
        return angle >= startAngle || angle <= endAngle;
    }
}

bool ARC_VIEW_ITEM::intersectsWithRect(const POINT2D& min, const POINT2D& max) const {
    // 简化实现：检查圆心到矩形的距离
    REAL closestX = std::max(min.x(), std::min(m_center.x(), max.x()));
    REAL closestY = std::max(min.y(), std::min(m_center.y(), max.y()));
    
    REAL distance = std::sqrt(
        (closestX - m_center.x()) * (closestX - m_center.x()) +
        (closestY - m_center.y()) * (closestY - m_center.y())
    );
    
    return distance <= m_radius + m_lineWidth / 2.0;
}

void ARC_VIEW_ITEM::rotate(REAL angle, const POINT2D& center) {
    VIEW_ITEM::rotate(angle, center);
    
    ROTATION2D rotation(angle);
    VECTOR2D deltaCenter = m_center - center;
    deltaCenter = rotation * deltaCenter;
    m_center = center + deltaCenter;
    
    m_startAngle += angle;
    m_endAngle += angle;
}

void ARC_VIEW_ITEM::scale(REAL factor, const POINT2D& center) {
    VIEW_ITEM::scale(factor, center);
    
    VECTOR2D deltaCenter = m_center - center;
    deltaCenter *= factor;
    m_center = center + deltaCenter;
    
    m_radius *= factor;
}

} // namespace eda::graphics
