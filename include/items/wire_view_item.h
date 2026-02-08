/*
 * wire_view_item.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Graphics view item class for electrical wires in SimpleEDA.
 *              Inherits from VIEW_ITEM and provides wire routing functionality.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef WIRE_VIEW_ITEM_H
#define WIRE_VIEW_ITEM_H

#include "view_item.h"
#include "pin_view_item.h"

// ========== 图形渲染层命名空间 ==========
namespace eda::graphics {

/**
 * @brief 导线/连接线视图项
 */
class WIRE_VIEW_ITEM : public VIEW_ITEM {
public:
    using Ptr = std::shared_ptr<WIRE_VIEW_ITEM>;

    WIRE_VIEW_ITEM();

    using PathPoints = std::vector<POINT2D>;

    const PathPoints& getPathPoints() const { return m_pathPoints; }
    void setPathPoints(const PathPoints& points) { m_pathPoints = points; }
    void addPathPoint(const POINT2D& point) { m_pathPoints.push_back(point); }
    void clearPathPoints() { m_pathPoints.clear(); }

    PIN_VIEW_ITEM::Ptr getStartPin() const { return m_startPin; }
    void setStartPin(PIN_VIEW_ITEM::Ptr pin) { m_startPin = pin; }

    PIN_VIEW_ITEM::Ptr getEndPin() const { return m_endPin; }
    void setEndPin(PIN_VIEW_ITEM::Ptr pin) { m_endPin = pin; }

    REAL getTotalLength() const;

    POINT2D getBoundingBoxMin() const override;
    POINT2D getBoundingBoxMax() const override;

    void draw(RENDERER& renderer) const override;
    bool containsPoint(const POINT2D& point) const override;
    bool intersectsWithRect(const POINT2D& min, const POINT2D& max) const override;

    void rotate(REAL angle, const POINT2D& center = POINT2D::Zero()) override;
    void scale(REAL factor, const POINT2D& center = POINT2D::Zero()) override;

private:
    PathPoints m_pathPoints;
    PIN_VIEW_ITEM::Ptr m_startPin;
    PIN_VIEW_ITEM::Ptr m_endPin;
};

} // namespace eda::graphics

#endif // WIRE_VIEW_ITEM_H
