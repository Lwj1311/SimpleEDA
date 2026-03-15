#ifndef RECT_VIEW_ITEM_H
#define RECT_VIEW_ITEM_H

#include "view_item.h"
#include "item_style.h"

namespace eda::graphics {

class RECT_VIEW_ITEM : public VIEW_ITEM {
public:
    using Ptr = std::shared_ptr<RECT_VIEW_ITEM>;

    explicit RECT_VIEW_ITEM();
    virtual ~RECT_VIEW_ITEM() = default;

    // ===== 矩形特有属性 =====
    void setRect(REAL x, REAL y, REAL w, REAL h);
    void setSize(const VECTOR2D& size) { m_size = size; }
    VECTOR2D getSize() const { return m_size; }

    // ===== 实现基类虚函数 =====
    void draw(RENDERER& renderer) const override;
    
    POINT2D getBoundingBoxMin() const override;
    POINT2D getBoundingBoxMax() const override;

    bool containsPoint(const POINT2D& point) const override;
    bool intersectsWithRect(const POINT2D& min, const POINT2D& max) const override;
    
    void Move(const POINT2D& aDelta) override { m_position += aDelta; }

    // 获取属性用于 Property Panel
    std::vector<PROPERTY_ENTRY> getProperties() override;

protected:
    VECTOR2D m_size = VECTOR2D::Zero(); // 矩形的宽高

    // RECT_STYLE_DATA    m_style_data;
};

} // namespace eda::graphics

#endif // RECT_VIEW_ITEM_H