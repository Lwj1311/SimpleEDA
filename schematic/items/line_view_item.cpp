/*
 * line_view_item.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of LINE_VIEW_ITEM class for line rendering.
 *              Provides functionality for line geometry and hit detection.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "items/line_view_item.h"
#include "view/renderer.h"
#include <QColor>
#include <cmath>

namespace eda::graphics {

// ========== LINE_VIEW_ITEM 实现 ==========

LINE_VIEW_ITEM::LINE_VIEW_ITEM()
    : VIEW_ITEM(TYPE_LINE) {
}

void LINE_VIEW_ITEM::setLineEndpoints(const POINT2D& start, const POINT2D& end) {
    m_startPoint = start;
    m_endPoint = end;
    // 更新位置为起点
    m_position = start;
}

REAL LINE_VIEW_ITEM::getLength() const {
    VECTOR2D delta = m_endPoint - m_startPoint;
    return delta.norm();
}

POINT2D LINE_VIEW_ITEM::getBoundingBoxMin() const {
    return POINT2D(
        std::min(m_startPoint.x(), m_endPoint.x()) - m_lineWidth / 2.0,
        std::min(m_startPoint.y(), m_endPoint.y()) - m_lineWidth / 2.0
    );
}

POINT2D LINE_VIEW_ITEM::getBoundingBoxMax() const {
    return POINT2D(
        std::max(m_startPoint.x(), m_endPoint.x()) + m_lineWidth / 2.0,
        std::max(m_startPoint.y(), m_endPoint.y()) + m_lineWidth / 2.0
    );
}

void LINE_VIEW_ITEM::draw(RENDERER& renderer) const {
    // Use style properties for drawing
    if (isSelected()) {
        // Create a modified style for selected state
        eda::graphics::LINE_STYLE_DATA selected_style;
        selected_style.color = COLOR4D(0.0, 1.0, 1.0, 1.0); // Cyan color
        selected_style.width = m_lineWidth * 1.5f; // Increase width
        selected_style.style = eda::graphics::LINE_STYLE::Solid;
        selected_style.cap = eda::graphics::LINE_CAP::Round;
        renderer.draw_line(m_startPoint, m_endPoint, selected_style);
    } else {
        // Create a style from VIEW_ITEM properties
        eda::graphics::LINE_STYLE_DATA style;
        // Convert stroke color from uint32_t to COLOR4D
        uint32_t stroke_color = m_strokeColor;
        style.color = COLOR4D(
            ((stroke_color >> 16) & 0xFF) / 255.0,
            ((stroke_color >> 8) & 0xFF) / 255.0,
            (stroke_color & 0xFF) / 255.0,
            ((stroke_color >> 24) & 0xFF) / 255.0
        );
        style.width = m_lineWidth;
        style.style = eda::graphics::LINE_STYLE::Solid;
        style.cap = eda::graphics::LINE_CAP::Round;
        renderer.draw_line(m_startPoint, m_endPoint, style);
    }
}

bool LINE_VIEW_ITEM::containsPoint(const POINT2D& point) const {
    // 判断点是否在直线附近（考虑线宽）
    VECTOR2D lineVec = m_endPoint - m_startPoint;
    VECTOR2D pointVec = point - m_startPoint;
    
    REAL lineLen = lineVec.norm();
    if (lineLen < 1e-6) {
        return (pointVec.norm() <= m_lineWidth / 2.0);
    }
    
    // 计算点到线的距离
    REAL t = pointVec.dot(lineVec) / (lineLen * lineLen);
    t = std::max(0.0, std::min(1.0, t));
    
    POINT2D closestPoint = m_startPoint + t * lineVec;
    REAL distance = (point - closestPoint).norm();
    
    return distance <= m_lineWidth / 2.0;
}

bool LINE_VIEW_ITEM::intersectsWithRect(const POINT2D& min, const POINT2D& max) const {
    // 判断直线是否与矩形相交
    POINT2D p1 = m_startPoint;
    POINT2D p2 = m_endPoint;
    
    // 简化实现：检查端点是否在矩形内或矩形是否包含直线
    bool p1InRect = (p1.x() >= min.x() && p1.x() <= max.x() &&
                     p1.y() >= min.y() && p1.y() <= max.y());
    bool p2InRect = (p2.x() >= min.x() && p2.x() <= max.x() &&
                     p2.y() >= min.y() && p2.y() <= max.y());
    
    if (p1InRect || p2InRect) return true;
    
    // 检查矩形的四条边与直线是否相交
    POINT2D rectCorners[4] = {
        {min.x(), min.y()}, {max.x(), min.y()},
        {max.x(), max.y()}, {min.x(), max.y()}
    };
    
    return false; // 简化版本
}

void LINE_VIEW_ITEM::rotate(REAL angle, const POINT2D& center) {
    VIEW_ITEM::rotate(angle, center);
    
    ROTATION2D rotation(angle);
    VECTOR2D deltaStart = m_startPoint - center;
    VECTOR2D deltaEnd = m_endPoint - center;
    
    deltaStart = rotation * deltaStart;
    deltaEnd = rotation * deltaEnd;
    
    m_startPoint = center + deltaStart;
    m_endPoint = center + deltaEnd;
}

void LINE_VIEW_ITEM::scale(REAL factor, const POINT2D& center) {
    VIEW_ITEM::scale(factor, center);
    
    VECTOR2D deltaStart = m_startPoint - center;
    VECTOR2D deltaEnd = m_endPoint - center;
    
    deltaStart *= factor;
    deltaEnd *= factor;
    
    m_startPoint = center + deltaStart;
    m_endPoint = center + deltaEnd;
}


bool LINE_VIEW_ITEM::hitTest(const POINT2D& point, REAL threshold) const {
    // 1. 计算线段向量和点击点向量
    VECTOR2D lineVec = m_endPoint - m_startPoint;
    VECTOR2D pointVec = point - m_startPoint;
    
    // 计算线段长度平方，用于投影计算
    REAL l2 = lineVec.x() * lineVec.x() + lineVec.y() * lineVec.y();
    
    // 定义总的选择半径：图形本身的一半宽度 + 外部传入的容差阈值
    // 这样即便线宽为 0，用户依然可以通过 threshold 选中直线
    REAL total_threshold = (m_lineWidth / 2.0) + threshold;

    // 2. 处理点退化情况（起始点和终止点重合）
    if (l2 < 1e-12) { // 使用更小的 epsilon
        return pointVec.norm() <= total_threshold;
    }
    
    // 3. 计算点到线段的投影参数 t (归一化到 0.0 - 1.0)
    // t = (pointVec · lineVec) / |lineVec|^2
    REAL t = pointVec.dot(lineVec) / l2;
    
    // 将 t 限制在 [0, 1] 范围内，确保找到的是线段上的最近点
    t = std::max(0.0, std::min(1.0, t));
    
    // 4. 计算最近点坐标
    POINT2D closestPoint = m_startPoint + t * lineVec;
    
    // 5. 判断点击点到线段的距离是否在允许范围内
    REAL distance = (point - closestPoint).norm();
    
    return distance <= total_threshold;
}

std::vector<PROPERTY_ENTRY> LINE_VIEW_ITEM::getProperties()
{
    // 1. 首先获取基类 (VIEW_ITEM) 的公共属性（如 UUID, 线宽, 颜色等）
    auto props = VIEW_ITEM::getProperties();

    // 2. 添加起点属性 (X, Y)
    props.push_back({"几何属性", "起点 X", (double)m_startPoint.x(), PROP_TYPE::NUMBER,
                     [this](QVariant v)
                     {
                         m_startPoint.x() = v.toDouble();
                         // 这里建议调用一个 update 信号或函数来触发界面刷新
                     }});

    props.push_back({"几何属性", "起点 Y", (double)m_startPoint.y(), PROP_TYPE::NUMBER,
                     [this](QVariant v)
                     {
                         m_startPoint.y() = v.toDouble();
                     }});

    // 3. 添加终点属性 (X, Y)
    props.push_back({"几何属性", "终点 X", (double)m_endPoint.x(), PROP_TYPE::NUMBER,
                     [this](QVariant v)
                     {
                         m_endPoint.x() = v.toDouble();
                     }});

    props.push_back({"几何属性", "终点 Y", (double)m_endPoint.y(), PROP_TYPE::NUMBER,
                     [this](QVariant v)
                     {
                         m_endPoint.y() = v.toDouble();
                     }});

    // 4. (可选) 添加一个只读的长度属性，方便用户查看
    props.push_back({"几何属性", "长度", (double)getLength(), PROP_TYPE::READ_ONLY, nullptr});

    return props;
}

void LINE_VIEW_ITEM::Move(const POINT2D& aDelta) 
{
    m_startPoint += aDelta;
    m_endPoint += aDelta;
}



} // namespace eda::graphics
