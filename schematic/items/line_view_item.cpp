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
#include "../view/units.h"
#include <magic_enum/magic_enum.hpp>

namespace eda::graphics
{

    // ========== LINE_VIEW_ITEM 实现 ==========

    LINE_VIEW_ITEM::LINE_VIEW_ITEM()
        : VIEW_ITEM(TYPE_LINE)
    {
        setLineWidth(2.0);
        setStrokeColor(0xFF0000FF); // 红色预览
    }

    void LINE_VIEW_ITEM::setLineEndpoints(const POINT2D &start, const POINT2D &end)
    {
        m_startPoint = start;
        m_endPoint = end;
        // 更新位置为起点
        m_position = start;
    }

    REAL LINE_VIEW_ITEM::getLength() const
    {
        VECTOR2D delta = m_endPoint - m_startPoint;
        return delta.norm();
    }

    POINT2D LINE_VIEW_ITEM::getBoundingBoxMin() const
    {
        return POINT2D(
            std::min(m_startPoint.x(), m_endPoint.x()) - m_lineWidth / 2.0,
            std::min(m_startPoint.y(), m_endPoint.y()) - m_lineWidth / 2.0);
    }

    POINT2D LINE_VIEW_ITEM::getBoundingBoxMax() const
    {
        return POINT2D(
            std::max(m_startPoint.x(), m_endPoint.x()) + m_lineWidth / 2.0,
            std::max(m_startPoint.y(), m_endPoint.y()) + m_lineWidth / 2.0);
    }

    void LINE_VIEW_ITEM::draw(RENDERER &renderer) const
    {
        // Use style properties for drawing
        if (!isVisible())
            return;

        if (isSelected())
        {
            // Create a modified style for selected state
            eda::graphics::LINE_STYLE_DATA selected_style;
            selected_style.color = COLOR4D(0.0, 1.0, 1.0, 1.0); // Cyan color
            selected_style.width = m_lineWidth * 1.5f;          // Increase width
            selected_style.style = eda::graphics::LINE_STYLE::Solid;
            selected_style.cap = eda::graphics::LINE_CAP::Round;
            renderer.draw_line(m_startPoint, m_endPoint, selected_style);
        }
        else
        {
            // Create a style from VIEW_ITEM properties
            eda::graphics::LINE_STYLE_DATA style;
            // Convert stroke color from uint32_t to COLOR4D
            uint32_t stroke_color = m_strokeColor;
            style.color = COLOR4D(
                ((stroke_color >> 16) & 0xFF) / 255.0,
                ((stroke_color >> 8) & 0xFF) / 255.0,
                (stroke_color & 0xFF) / 255.0,
                ((stroke_color >> 24) & 0xFF) / 255.0);
            style.width = m_lineWidth;
            style.style = m_style;
            style.cap = eda::graphics::LINE_CAP::Round;
            renderer.draw_line(m_startPoint, m_endPoint, style);
        }
    }

    bool LINE_VIEW_ITEM::containsPoint(const POINT2D &point) const
    {
        // 判断点是否在直线附近（考虑线宽）
        VECTOR2D lineVec = m_endPoint - m_startPoint;
        VECTOR2D pointVec = point - m_startPoint;

        REAL lineLen = lineVec.norm();
        if (lineLen < 1e-6)
        {
            return (pointVec.norm() <= m_lineWidth / 2.0);
        }

        // 计算点到线的距离
        REAL t = pointVec.dot(lineVec) / (lineLen * lineLen);
        t = std::max(0.0, std::min(1.0, t));

        POINT2D closestPoint = m_startPoint + t * lineVec;
        REAL distance = (point - closestPoint).norm();

        return distance <= m_lineWidth / 2.0;
    }

    void LINE_VIEW_ITEM::rotate(REAL angle, const POINT2D &center)
    {
        VIEW_ITEM::rotate(angle, center);

        ROTATION2D rotation(angle);
        VECTOR2D deltaStart = m_startPoint - center;
        VECTOR2D deltaEnd = m_endPoint - center;

        deltaStart = rotation * deltaStart;
        deltaEnd = rotation * deltaEnd;

        m_startPoint = center + deltaStart;
        m_endPoint = center + deltaEnd;
    }

    void LINE_VIEW_ITEM::scale(REAL factor, const POINT2D &center)
    {
        VIEW_ITEM::scale(factor, center);

        VECTOR2D deltaStart = m_startPoint - center;
        VECTOR2D deltaEnd = m_endPoint - center;

        deltaStart *= factor;
        deltaEnd *= factor;

        m_startPoint = center + deltaStart;
        m_endPoint = center + deltaEnd;
    }

    bool LINE_VIEW_ITEM::hitTest(const POINT2D &point, REAL threshold) const
    {
        // 1. 计算线段向量和点击点向量
        VECTOR2D lineVec = m_endPoint - m_startPoint;
        VECTOR2D pointVec = point - m_startPoint;

        // 计算线段长度平方，用于投影计算
        REAL l2 = lineVec.x() * lineVec.x() + lineVec.y() * lineVec.y();

        // 定义总的选择半径：图形本身的一半宽度 + 外部传入的容差阈值
        // 这样即便线宽为 0，用户依然可以通过 threshold 选中直线
        REAL total_threshold = (m_lineWidth / 2.0) + threshold;

        // 2. 处理点退化情况（起始点和终止点重合）
        if (l2 < 1e-12)
        { // 使用更小的 epsilon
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
        props.push_back({"几何属性", "起点 X", Units::internal_to_mm(m_startPoint.x()), PROP_TYPE::NUMBER,
                         [this](QVariant v)
                         {
                             m_startPoint.x() = Units::mm_to_internal(v.toDouble());
                             // 这里建议调用一个 update 信号或函数来触发界面刷新
                         }});

        props.push_back({"几何属性", "起点 Y", Units::internal_to_mm(m_startPoint.y()), PROP_TYPE::NUMBER,
                         [this](QVariant v)
                         {
                             m_startPoint.y() = Units::mm_to_internal(v.toDouble());
                         }});

        // 3. 添加终点属性 (X, Y)
        props.push_back({"几何属性", "终点 X", Units::internal_to_mm(m_endPoint.y()), PROP_TYPE::NUMBER,
                         [this](QVariant v)
                         {
                             m_endPoint.x() = Units::mm_to_internal(v.toDouble());
                         }});

        props.push_back({"几何属性", "终点 Y", Units::internal_to_mm(m_endPoint.y()), PROP_TYPE::NUMBER,
                         [this](QVariant v)
                         {
                             m_endPoint.y() = Units::mm_to_internal(v.toDouble());
                         }});

        // 4. (可选) 添加一个只读的长度属性，方便用户查看
        props.push_back({"几何属性", "长度", Units::internal_to_mm(getLength()), PROP_TYPE::READ_ONLY, nullptr});

        // --- 显示属性：颜色 ---
        props.push_back({"显示属性", "线颜色",
                         getStrokeColor(),
                         PROP_TYPE::COLOR,
                         [this](QVariant v)
                         {
                             setStrokeColor(v.toUInt());
                         }});

        // --- 显示属性：线宽 ---
        props.push_back({"显示属性", "线宽 (mm)",
                         getLineWidth(),
                         PROP_TYPE::NUMBER,
                         [this](QVariant v)
                         {
                             setLineWidth(v.toDouble());
                         }});

        // --- 显示属性：线型 (实线, 虚线, 点线) ---
        props.push_back({"显示属性", "线型",
                         QString::fromStdString(std::string(magic_enum::enum_name(getStyle()))),
                         PROP_TYPE::LIST,
                         [this](QVariant v)
                         {
                             std::string str = v.toString().toStdString();
                             if (auto result = magic_enum::enum_cast<LINE_STYLE>(str))
                             {
                                 setStyle(*result);
                             }
                         },
                         []()
                         {
                             // 定义可选线型列表
                             QStringList styles;
                             for (auto name : magic_enum::enum_names<LINE_STYLE>())
                             {
                                 styles << QString::fromStdString(std::string(name));
                             }
                             return QVariant(styles);
                         }()});

        return props;
    }

    void LINE_VIEW_ITEM::Move(const POINT2D &aDelta)
    {
        m_startPoint += aDelta;
        m_endPoint += aDelta;
    }

    /**
     * 判断线段 (m_startPoint -> m_endPoint) 与轴对齐矩形 (min, max) 是否相交
     * 采用改进的 Liang-Barsky 算法，针对 EDA 高精度单位进行了优化
     */
    bool LINE_VIEW_ITEM::intersectsWithRect(const POINT2D &min, const POINT2D &max) const
    {
        const POINT2D &p1 = m_startPoint;
        const POINT2D &p2 = m_endPoint;

        // ========== 1. 快速排斥实验 (Bounding Box Check) ==========
        // 如果线段的外接矩形与目标矩形完全不重叠，则一定不相交。
        // 这能有效解决你提到的“在斜线上方/下方反选矩形框导致误判”的问题。
        if (std::max(p1.x(), p2.x()) < min.x() || std::min(p1.x(), p2.x()) > max.x() ||
            std::max(p1.y(), p2.y()) < min.y() || std::min(p1.y(), p2.y()) > max.y())
        {
            return false;
        }

        // ========== 2. 参数化线段相交算法 (Liang-Barsky) ==========
        // 线段方程: P(t) = p1 + t * (p2 - p1), 其中 t 属于 [0, 1]
        double tMin = 0.0;
        double tMax = 1.0;

        double dx = static_cast<double>(p2.x() - p1.x());
        double dy = static_cast<double>(p2.y() - p1.y());

        // 针对 10e6 单位定义的微小容差
        // 如果你的单位是整型，1e-9 已经远小于最小物理单位 (1nm)
        const double EPS = 1e-9;

        // 内部 Lambda 函数：用于根据矩形边界裁剪参数 t 的范围
        auto clip = [&](double p, double q) -> bool
        {
            if (std::abs(p) < EPS)
            {
                // 线段与该边界平行。如果 q < 0，说明线段在边界外侧，无相交
                return q >= -EPS;
            }

            double r = q / p;
            if (p < 0)
            {
                // 线段从外向内穿过该边界
                if (r > tMax + EPS)
                    return false;
                if (r > tMin)
                    tMin = r;
            }
            else
            {
                // 线段从内向外穿过该边界
                if (r < tMin - EPS)
                    return false;
                if (r < tMax)
                    tMax = r;
            }
            return true;
        };

        // 分别检查 X 方向（左右边界）和 Y 方向（上下边界）
        // 参数 p 定义了方向（相对于边界的法线），q 定义了起点到边界的距离
        if (!clip(-dx, static_cast<double>(p1.x() - min.x())))
            return false; // 左边界
        if (!clip(dx, static_cast<double>(max.x() - p1.x())))
            return false; // 右边界
        if (!clip(-dy, static_cast<double>(p1.y() - min.y())))
            return false; // 下边界
        if (!clip(dy, static_cast<double>(max.y() - p1.y())))
            return false; // 上边界

        // 如果最终有效区间 [tMin, tMax] 仍然存在，则说明有相交部分
        return tMax >= tMin - EPS;
    }

} // namespace eda::graphics
