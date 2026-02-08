/*
 * text_view_item.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Graphics view item class for text rendering in SimpleEDA.
 *              Inherits from VIEW_ITEM and provides text-specific functionality.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef TEXT_VIEW_ITEM_H
#define TEXT_VIEW_ITEM_H

#include "view_item.h"

// ========== 图形渲染层命名空间 ==========
namespace eda::graphics {

/**
 * @brief 文本视图项
 */
class TEXT_VIEW_ITEM : public VIEW_ITEM {
public:
    using Ptr = std::shared_ptr<TEXT_VIEW_ITEM>;

    enum class HAlign {
        LEFT = 0,
        CENTER = 1,
        RIGHT = 2
    };

    enum class VAlign {
        TOP = 0,
        MIDDLE = 1,
        BOTTOM = 2
    };

    TEXT_VIEW_ITEM();

    std::string getText() const { return m_text; }
    void setText(const std::string& text) { m_text = text; }

    REAL getFontSize() const { return m_fontSize; }
    void setFontSize(REAL size) { m_fontSize = std::max(1.0, size); }

    HAlign getHorizontalAlign() const { return m_hAlign; }
    void setHorizontalAlign(HAlign align) { m_hAlign = align; }

    VAlign getVerticalAlign() const { return m_vAlign; }
    void setVerticalAlign(VAlign align) { m_vAlign = align; }

    REAL getRotationAngle() const { return m_rotationAngle; }
    void setRotationAngle(REAL angle) { m_rotationAngle = angle; }

    POINT2D getBoundingBoxMin() const override;
    POINT2D getBoundingBoxMax() const override;

    void draw(RENDERER& renderer) const override;
    bool containsPoint(const POINT2D& point) const override;
    bool intersectsWithRect(const POINT2D& min, const POINT2D& max) const override;

    void rotate(REAL angle, const POINT2D& center = POINT2D::Zero()) override;
    void scale(REAL factor, const POINT2D& center = POINT2D::Zero()) override;

private:
    std::string m_text;
    REAL m_fontSize = 12.0;
    HAlign m_hAlign = HAlign::CENTER;
    VAlign m_vAlign = VAlign::MIDDLE;
    REAL m_rotationAngle = 0.0;
};

} // namespace eda::graphics

#endif // TEXT_VIEW_ITEM_H
