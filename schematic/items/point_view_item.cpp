/*
 * point_view_item.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-03-03
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of POINT_VIEW_ITEM class for SimpleEDA application,
 *              responsible for rendering points on the canvas.
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "point_view_item.h"
#include "../view/renderer.h"
#include "../view/units.h"
#include <magic_enum/magic_enum.hpp>

namespace eda::graphics
{

    POINT_VIEW_ITEM::POINT_VIEW_ITEM() : VIEW_ITEM(TYPE_POINT)

    {
    }

    POINT_VIEW_ITEM::~POINT_VIEW_ITEM()
    {
    }

    void POINT_VIEW_ITEM::setPosition(const POINT2D &pos)
    {
        m_position = pos;
    }

    POINT2D POINT_VIEW_ITEM::getPosition() const
    {
        return m_position;
    }

    void POINT_VIEW_ITEM::setPointStyle(const POINT_SHAPE_DATA &style)
    {
        m_pointStyle = style;
    }

    POINT_SHAPE_DATA POINT_VIEW_ITEM::getPointStyle() const
    {
        return m_pointStyle;
    }

    void POINT_VIEW_ITEM::setPointSize(double size)
    {
        m_pointStyle.size = size;
    }

    double POINT_VIEW_ITEM::getPointSize() const
    {
        return m_pointStyle.size;
    }

    void POINT_VIEW_ITEM::setPointShape(const POINT_SHAPE &shape)
    {
        m_pointStyle.shape = shape;
    }

    POINT_SHAPE POINT_VIEW_ITEM::getPointShape() const
    {
        return m_pointStyle.shape;
    }

    void POINT_VIEW_ITEM::setFillColor(uint32_t color)
    {
        // Convert uint32_t color to COLOR4D
        m_pointStyle.color = COLOR4D(
            ((color >> 16) & 0xFF) / 255.0,
            ((color >> 8) & 0xFF) / 255.0,
            (color & 0xFF) / 255.0,
            ((color >> 24) & 0xFF) / 255.0);
    }

    uint32_t POINT_VIEW_ITEM::getFillColor() const
    {
        // Convert COLOR4D to uint32_t color
        const COLOR4D &color = m_pointStyle.color;
        return (
            (static_cast<uint32_t>(color(0) * 255) << 16) |
            (static_cast<uint32_t>(color(1) * 255) << 8) |
            static_cast<uint32_t>(color(2) * 255) |
            (static_cast<uint32_t>(color(3) * 255) << 24));
    }

    void POINT_VIEW_ITEM::draw(RENDERER &renderer) const
    {
        // Use the renderer to draw the point
        if (!isVisible())
            return;

        if (isSelected())
        {
            // Create a modified style for selected state
            eda::graphics::POINT_SHAPE_DATA selected_style = m_pointStyle;
            selected_style.color = COLOR4D(0.0, 1.0, 1.0, 1.0); // Cyan color
            selected_style.size = m_pointStyle.size * 1.5;      // Increase size
            renderer.draw_point(m_position, selected_style);
        }
        else
        {
            // Use the normal style
            renderer.draw_point(m_position, m_pointStyle);
        }
    }

    POINT2D POINT_VIEW_ITEM::getBoundingBoxMin() const
    {
        // Calculate bounding box around the point
        double halfSize = m_pointStyle.size / 2.0;
        return POINT2D(m_position.x() - halfSize, m_position.y() - halfSize);
    }

    POINT2D POINT_VIEW_ITEM::getBoundingBoxMax() const
    {
        // Calculate bounding box around the point
        double halfSize = m_pointStyle.size / 2.0;
        return POINT2D(m_position.x() + halfSize, m_position.y() + halfSize);
    }

    bool POINT_VIEW_ITEM::containsPoint(const POINT2D &point) const
    {
        // Check if the point is within the bounding box of this point
        double halfSize = m_pointStyle.size / 2.0;
        return point.x() >= m_position.x() - halfSize &&
               point.x() <= m_position.x() + halfSize &&
               point.y() >= m_position.y() - halfSize &&
               point.y() <= m_position.y() + halfSize;
    }

    bool POINT_VIEW_ITEM::intersectsWithRect(const POINT2D &min, const POINT2D &max) const
    {
        // Check if the bounding box of this point intersects with the given rectangle
        POINT2D boxMin = getBoundingBoxMin();
        POINT2D boxMax = getBoundingBoxMax();

        return boxMin.x() <= max.x() && boxMax.x() >= min.x() &&
               boxMin.y() <= max.y() && boxMax.y() >= min.y();
    }

    void POINT_VIEW_ITEM::Move(const POINT2D &aDelta)
    {
        m_position += aDelta;
    }

    std::vector<PROPERTY_ENTRY> POINT_VIEW_ITEM::getProperties()
    {
        std::vector<PROPERTY_ENTRY> props = VIEW_ITEM::getProperties();

        props.push_back({"几何位置", "坐标 X (mm)",
                         Units::internal_to_mm(m_position.x()),
                         PROP_TYPE::NUMBER,
                         [this](QVariant v)
                         {
                             m_position.x() = Units::mm_to_internal(v.toDouble());
                         }});

        // Y 坐标
        props.push_back({"几何位置", "坐标 Y (mm)",
                         Units::internal_to_mm(m_position.y()),
                         PROP_TYPE::NUMBER,
                         [this](QVariant v)
                         {
                             m_position.y() = Units::mm_to_internal(v.toDouble());
                         }});

        props.push_back({"样式属性", "填充颜色", getFillColor(), PROP_TYPE::COLOR,
                         [this](QVariant v)
                         {
                             setFillColor(v.toUInt());
                         }});

        // QStringList shapeOptions;
        // for (auto name : magic_enum::enum_names<POINT_SHAPE>()) {
        //     shapeOptions << QString::fromStdString(std::string(name));
        // }

        props.push_back({"样式属性",
                         "形状",
                         QString::fromStdString(std::string(magic_enum::enum_name(getPointShape()))),
                         PROP_TYPE::LIST,
                         [this](QVariant v)
                         {
                             // 1. 将 QVariant 转为 std::string
                             std::string str = v.toString().toStdString();

                             // 2. 尝试转换字符串为枚举
                             auto result = magic_enum::enum_cast<POINT_SHAPE>(str);

                             // 3. 检查转换是否成功
                             if (result.has_value())
                             {
                                 setPointShape(result.value());
                             }
                         },
                         []() {
                            QStringList list;
                            for (auto name : magic_enum::enum_names<POINT_SHAPE>()) {
                                list << QString::fromStdString(std::string(name));
                            }
                            return QVariant(list);
                        }()
                        });

        return props;
    }

} // namespace eda::graphics
