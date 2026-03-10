/*
 * line_view_item.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Graphics view item class for line rendering in SimpleEDA.
 *              Inherits from VIEW_ITEM and provides line-specific functionality.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef LINE_VIEW_ITEM_H
#define LINE_VIEW_ITEM_H

#include "view_item.h"
#include "item_style.h"

// ========== 图形渲染层命名空间 ==========
namespace eda::graphics {

/**
 * @brief 直线视图项
 */
class LINE_VIEW_ITEM : public VIEW_ITEM {
public:
    using Ptr = std::shared_ptr<LINE_VIEW_ITEM>;

    LINE_VIEW_ITEM();

    POINT2D getStartPoint() const { return m_startPoint; }
    void setStartPoint(const POINT2D& pt) { m_startPoint = pt; }

    POINT2D getEndPoint() const { return m_endPoint; }
    void setEndPoint(const POINT2D& pt) { m_endPoint = pt; }

    void setLineEndpoints(const POINT2D& start, const POINT2D& end);
    REAL getLength() const;

    POINT2D getBoundingBoxMin() const override;
    POINT2D getBoundingBoxMax() const override;

    void draw(RENDERER& renderer) const override;
    bool containsPoint(const POINT2D& point) const override;
    bool intersectsWithRect(const POINT2D& min, const POINT2D& max) const override;

    void rotate(REAL angle, const POINT2D& center = POINT2D::Zero()) override;
    void scale(REAL factor, const POINT2D& center = POINT2D::Zero()) override;

    void setStyle(const LINE_STYLE& style) { m_style = style; }
    const LINE_STYLE& getStyle() const { return m_style; }

    bool hitTest(const POINT2D& point, REAL threshold) const override;

    virtual std::vector<PROPERTY_ENTRY> getProperties() override;

    virtual void Move(const POINT2D& aDelta) override;

private:
    POINT2D m_startPoint = POINT2D::Zero();
    POINT2D m_endPoint = POINT2D(1.0, 0.0);
    LINE_STYLE m_style; // 控制 OpenGL 绘制表现
};

} // namespace eda::graphics

#endif // LINE_VIEW_ITEM_H
