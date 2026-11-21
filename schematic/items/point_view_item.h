/*
 * point_view_item.h
 *
 * Author: Liu Weijian
 * Date: 2026-03-03
 * Email: lweijian210@gmail.com
 *
 * Description: Point view item class for SimpleEDA application, responsible for
 *              rendering points on the canvas.
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef POINT_VIEW_ITEM_H
#define POINT_VIEW_ITEM_H

#include "view_item.h"
#include "item_style.h"

namespace eda::graphics {

class POINT_VIEW_ITEM : public VIEW_ITEM
{
public:
    POINT_VIEW_ITEM();
    ~POINT_VIEW_ITEM();

    // Set point position
    void setPosition(const POINT2D& pos);
    POINT2D getPosition() const;

    // Set point style
    void setPointStyle(const POINT_SHAPE_DATA& style);
    POINT_SHAPE_DATA getPointStyle() const;

    void setPointShape( const POINT_SHAPE& shape);
    POINT_SHAPE getPointShape() const;

    // Set point size (backward compatibility)
    void setPointSize(double size);
    double getPointSize() const;

    // Set point color (backward compatibility)
    void setFillColor(uint32_t color);
    uint32_t getFillColor() const;

    std::vector<PROPERTY_ENTRY> getProperties() override;

    // Override from VIEW_ITEM
    void draw(RENDERER& renderer) const override;
    POINT2D getBoundingBoxMin() const override;
    POINT2D getBoundingBoxMax() const override;
    bool containsPoint(const POINT2D& point) const override;
    bool intersectsWithRect(const POINT2D& min, const POINT2D& max) const override;

    virtual void Move(const POINT2D& aDelta) override;

private:
    // POINT2D m_position;
    POINT_SHAPE_DATA m_pointStyle;
};

} // namespace eda::graphics

#endif // POINT_VIEW_ITEM_H
