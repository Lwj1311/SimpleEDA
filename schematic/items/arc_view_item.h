/*
 * arc_view_item.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Graphics view item class for arc rendering in SimpleEDA.
 *              Inherits from VIEW_ITEM and provides arc-specific functionality.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef ARC_VIEW_ITEM_H
#define ARC_VIEW_ITEM_H

#include "view_item.h"

// ========== 图形渲染层命名空间 ==========
namespace eda::graphics {

/**
 * @brief 圆弧视图项
 */
class ARC_VIEW_ITEM : public VIEW_ITEM {
public:
    using Ptr = std::shared_ptr<ARC_VIEW_ITEM>;

    ARC_VIEW_ITEM();

    POINT2D getCenter() const { return m_center; }
    void setCenter(const POINT2D& center) { m_center = center; }

    REAL getRadius() const { return m_radius; }
    void setRadius(REAL radius) { m_radius = std::max(0.0, radius); }

    REAL getStartAngle() const { return m_startAngle; }
    void setStartAngle(REAL angle) { m_startAngle = angle; }

    REAL getEndAngle() const { return m_endAngle; }
    void setEndAngle(REAL angle) { m_endAngle = angle; }

    void setArc(const POINT2D& center, REAL radius, REAL startAngle, REAL endAngle);

    POINT2D getBoundingBoxMin() const override;
    POINT2D getBoundingBoxMax() const override;

    void draw(RENDERER& renderer) const override;
    bool containsPoint(const POINT2D& point) const override;
    bool intersectsWithRect(const POINT2D& min, const POINT2D& max) const override;

    void rotate(REAL angle, const POINT2D& center = POINT2D::Zero()) override;
    void scale(REAL factor, const POINT2D& center = POINT2D::Zero()) override;

private:
    POINT2D m_center = POINT2D::Zero();
    REAL m_radius = 1.0;
    REAL m_startAngle = 0.0;
    REAL m_endAngle = PI / 2.0;
};

} // namespace eda::graphics

#endif // ARC_VIEW_ITEM_H
