/*
 * pin_view_item.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Graphics view item class for electronic pins in SimpleEDA.
 *              Inherits from VIEW_ITEM and provides pin-specific functionality.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef PIN_VIEW_ITEM_H
#define PIN_VIEW_ITEM_H

#include "view_item.h"
#include "item_style.h"

// ========== 图形渲染层命名空间 ==========
namespace eda::graphics {

/**
 * @brief 引脚视图项
 */
class PIN_VIEW_ITEM : public VIEW_ITEM {
public:
    using Ptr = std::shared_ptr<PIN_VIEW_ITEM>;

    enum class PinType {
        INPUT = 0,
        OUTPUT = 1,
        BIDIR = 2,
        POWER = 3,
        GROUND = 4,
        NC = 5
    };

    enum class PinShape {
        CIRCLE = 0,
        SQUARE = 1,
        DIAMOND = 2,
        TRIANGLE = 3
    };

    PIN_VIEW_ITEM();

    std::string getPinName() const { return m_pinName; }
    void setPinName(const std::string& name) { m_pinName = name; }

    uint32_t getPinNumber() const { return m_pinNumber; }
    void setPinNumber(uint32_t num) { m_pinNumber = num; }

    PinType getPinType() const { return m_pinType; }
    void setPinType(PinType type) { m_pinType = type; }

    PinShape getPinShape() const { return m_pinShape; }
    void setPinShape(PinShape shape) { m_pinShape = shape; }

    REAL getPinSize() const { return m_pinSize; }
    void setPinSize(REAL size) { m_pinSize = std::max(0.1, size); }

    POINT2D getConnectionPoint() const { return m_connectionPoint; }
    void setConnectionPoint(const POINT2D& pt) { m_connectionPoint = pt; }

    // Point style methods
    POINT_STYLE_DATA getPointStyle() const { return m_pointStyle; }
    void setPointStyle(const POINT_STYLE_DATA& style) { m_pointStyle = style; }

    POINT2D getBoundingBoxMin() const override;
    POINT2D getBoundingBoxMax() const override;

    void draw(RENDERER& renderer) const override;
    bool containsPoint(const POINT2D& point) const override;
    bool intersectsWithRect(const POINT2D& min, const POINT2D& max) const override;

private:
    std::string m_pinName;
    uint32_t m_pinNumber = 0;
    PinType m_pinType = PinType::BIDIR;
    PinShape m_pinShape = PinShape::CIRCLE;
    REAL m_pinSize = 2.0;
    POINT2D m_connectionPoint = POINT2D::Zero();
    POINT_STYLE_DATA m_pointStyle; // Point style data
};

} // namespace eda::graphics

#endif // PIN_VIEW_ITEM_H
