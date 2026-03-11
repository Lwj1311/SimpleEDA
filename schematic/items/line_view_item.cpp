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

#include "line_view_item.h"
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


template <typename T>
inline bool haveOppositeSigns(T a, T b) {
    return (a < 0) != (b < 0);
}

bool LINE_VIEW_ITEM::intersectsWithRect(const POINT2D& min, const POINT2D& max) const {
    const POINT2D& p1 = m_startPoint;  // 线段起点
    const POINT2D& p2 = m_endPoint;    // 线段终点
    const REAL EPS = 1e-9;             // 浮点精度容差，避免精度误差导致误判

    // ========== 场景1：线段端点在矩形内 → 直接相交 ==========
    // Eigen::Vector2 的数组访问：x()=operator[](0), y()=operator[](1)
    auto isPointInRect = [&](const POINT2D& p) -> bool {
        return (p.x() >= min.x() - EPS && p.x() <= max.x() + EPS &&
                p.y() >= min.y() - EPS && p.y() <= max.y() + EPS);
    };

    if (isPointInRect(p1) || isPointInRect(p2)) {
        return true;
    }

    // ========== 定义矩形的四条边（轴对齐） ==========
    // 边0: 底边 (min.x,min.y) → (max.x,min.y)
    // 边1: 右边 (max.x,min.y) → (max.x,max.y)
    // 边2: 顶边 (max.x,max.y) → (min.x,max.y)
    // 边3: 左边 (min.x,max.y) → (min.x,min.y)
    POINT2D rectEdges[4][2] = {
        {POINT2D(min.x(), min.y()), POINT2D(max.x(), min.y())},  // 底边
        {POINT2D(max.x(), min.y()), POINT2D(max.x(), max.y())},  // 右边
        {POINT2D(max.x(), max.y()), POINT2D(min.x(), max.y())},  // 顶边
        {POINT2D(min.x(), max.y()), POINT2D(min.x(), min.y())}   // 左边
    };

    // ========== 场景2：检查线段与矩形任意边是否相交 ==========
    // 辅助函数：计算二维向量的叉积（Eigen::Vector2 无直接叉积，手动实现）
    auto cross2D = [](const POINT2D& a, const POINT2D& b) -> REAL {
        return a.x() * b.y() - a.y() * b.x();
    };

    // 遍历矩形四条边，判断与当前线段是否相交
    for (int i = 0; i < 4; ++i) {
        const POINT2D& r1 = rectEdges[i][0];  // 矩形边起点
        const POINT2D& r2 = rectEdges[i][1];  // 矩形边终点

        // 向量定义：简化跨立实验计算
        const POINT2D v_seg = p2 - p1;        // 线段方向向量 (p2-p1)
        const POINT2D v_rect = r2 - r1;       // 矩形边方向向量 (r2-r1)
        const POINT2D v_p1r1 = r1 - p1;       // 向量 (r1-p1)
        const POINT2D v_p1r2 = r2 - p1;       // 向量 (r2-p1)
        const POINT2D v_r1p1 = p1 - r1;       // 向量 (p1-r1)
        const POINT2D v_r1p2 = p2 - r1;       // 向量 (p2-r1)

        // 跨立实验核心：计算叉积判断相对位置
        const REAL cp1 = cross2D(v_seg, v_p1r1);  // (p2-p1) × (r1-p1)
        const REAL cp2 = cross2D(v_seg, v_p1r2);  // (p2-p1) × (r2-p1)
        const REAL cp3 = cross2D(v_rect, v_r1p1); // (r2-r1) × (p1-r1)
        const REAL cp4 = cross2D(v_rect, v_r1p2); // (r2-r1) × (p2-r1)

        // 1. 两条线段互相跨立 → 相交（符号相反）
        if (haveOppositeSigns(cp1, cp2) && haveOppositeSigns(cp3, cp4)) {
            return true;
        }

        // 2. 处理边界情况：点在线上/端点重合（叉积接近0）
        if (fabs(cp1) < EPS && isPointInRect(r1)) return true;
        if (fabs(cp2) < EPS && isPointInRect(r2)) return true;
        if (fabs(cp3) < EPS && isPointInRect(p1)) return true;
        if (fabs(cp4) < EPS && isPointInRect(p2)) return true;
    }

    // ========== 所有场景不满足 → 不相交 ==========
    return false;
}

// 辅助函数：判断两个数是否符号相反（内联/全局均可，建议放在类内或头文件）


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
