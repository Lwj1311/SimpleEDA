#include "rect_view_item.h"
#include <QColor>
#include <cmath>
#include "../view/units.h"
#include "../view/renderer.h"
#include <magic_enum/magic_enum.hpp>

namespace eda::graphics {

RECT_VIEW_ITEM::RECT_VIEW_ITEM() 
    : VIEW_ITEM(TYPE_RECTANGLE)
{
    m_fillColor = 0x3399FF80; // 默认给个淡蓝色半透明填充
    m_strokeColor = 0x0000FFFF; // 蓝色描边
}

void RECT_VIEW_ITEM::setRect(REAL x, REAL y, REAL w, REAL h) {
    m_position = POINT2D(x, y);
    m_size = VECTOR2D(w, h);
}

POINT2D RECT_VIEW_ITEM::getBoundingBoxMin() const {
    // 处理负宽高的情况，确保 Min 永远是左上角
    return POINT2D(std::min(m_position.x(), m_position.x() + m_size.x()),
                   std::min(m_position.y(), m_position.y() + m_size.y()));
}

POINT2D RECT_VIEW_ITEM::getBoundingBoxMax() const {
    return POINT2D(std::max(m_position.x(), m_position.x() + m_size.x()),
                   std::max(m_position.y(), m_position.y() + m_size.y()));
}

// void RECT_VIEW_ITEM::draw(RENDERER& renderer) const {
//     if (!isVisible()) return;
    
//     // 调用渲染器接口（假设你的 RENDERER 有 DrawRect 方法）
//     // renderer.DrawRect(m_position, m_size, m_lineWidth, strokeColorToColor4D(), fillColorToColor4D());
//     POINT2D min = getBoundingBoxMin();
//     POINT2D max = getBoundingBoxMax();
//     RECT_STYLE_DATA data;
//     renderer.draw_rectangle(min,max, m_fillColor, false );
// }

void RECT_VIEW_ITEM::draw(RENDERER& renderer) const 
{
    if (!isVisible()) return;

    POINT2D min = getBoundingBoxMin();
    POINT2D max = getBoundingBoxMax();
    eda::graphics::RECT_STYLE_DATA style;

    if (isSelected()) 
    {
        // 选中状态：通常显示高亮边框，甚至可以取消填充以突出选中框
        style.strokeColor = COLOR4D(0.0, 1.0, 1.0, 1.0); // 青色高亮
        style.strokeWidth = m_lineWidth * 1.5f;          // 加粗边框
        style.lineStyle = eda::graphics::LINE_STYLE::Solid;
        style.fillStyle = eda::graphics::FILL_STYLE::Solid; // 选中时通常不填充或半透明
        style.cornerRadius = 0.1; 
    } 
    else 
    {
        // 普通状态：转换存储的颜色属性
        style.strokeColor = uint32ToColor4D(m_strokeColor);
        style.fillColor   = uint32ToColor4D(m_fillColor);
        style.strokeWidth = m_lineWidth;
        style.lineStyle   = eda::graphics::LINE_STYLE::Solid;
        style.fillStyle   = eda::graphics::FILL_STYLE::Solid;
        style.cornerRadius = 0.1;
    }

    // 调用之前优化的渲染接口
    renderer.draw_rectangle(min, max, style);
}

bool RECT_VIEW_ITEM::containsPoint(const POINT2D& point) const {
    POINT2D min = getBoundingBoxMin();
    POINT2D max = getBoundingBoxMax();
    
    return (point.x() >= min.x() && point.x() <= max.x() &&
            point.y() >= min.y() && point.y() <= max.y());
}

bool RECT_VIEW_ITEM::intersectsWithRect(const POINT2D& min, const POINT2D& max) const {
    POINT2D selfMin = getBoundingBoxMin();
    POINT2D selfMax = getBoundingBoxMax();

    return !(max.x() < selfMin.x() || min.x() > selfMax.x() ||
             max.y() < selfMin.y() || min.y() > selfMax.y());
}

// std::vector<PROPERTY_ENTRY> RECT_VIEW_ITEM::getProperties() {
//     auto props = VIEW_ITEM::getProperties(); // 获取基类属性 (UUID, Position等)

//     props.push_back({"矩形几何", "宽度", m_size.x(), PROP_TYPE::NUMBER, [this](QVariant v){
//         m_size.x() = v.toDouble();
//     }});

//     props.push_back({"矩形几何", "高度", m_size.y(), PROP_TYPE::NUMBER, [this](QVariant v){
//         m_size.y() = v.toDouble();
//     }});

//     return props;
// }

std::vector<PROPERTY_ENTRY> RECT_VIEW_ITEM::getProperties() {
    // 1. 获取基类属性 (通常包含 UUID, 层级, 基础坐标 Position, 基础线宽等)
    auto props = VIEW_ITEM::getProperties(); 

    // 2. 矩形几何尺寸 (Width, Height)
    props.push_back({"矩形几何", "宽度", Units::internal_to_mm(m_size.x()) , PROP_TYPE::NUMBER, [this](QVariant v){
        m_size.x() = Units::mm_to_internal(v.toDouble()) ;
        // updateBoundingBox(); // 尺寸变化需更新包围盒
    }});

    props.push_back({"矩形几何", "高度", Units::internal_to_mm(m_size.y()), PROP_TYPE::NUMBER, [this](QVariant v){
        m_size.y() =Units::mm_to_internal(v.toDouble()) ;
        // updateBoundingBox();
    }});

    // props.push_back({"矩形几何", "圆角半径", m_cornerRadius, PROP_TYPE::NUMBER, [this](QVariant v){
    //     m_cornerRadius = std::max(0.0, v.toDouble());
    // }});

    // 3. 填充属性 (Fill)
    // props.push_back({"填充样式", "填充模式", (int)m_fillStyle, PROP_TYPE::ENUM, [this](QVariant v){
    //     m_fillStyle = static_cast<eda::graphics::FILL_STYLE>(v.toInt());
    // }});

    props.push_back({"填充样式", "填充颜色", m_fillColor, PROP_TYPE::COLOR, [this](QVariant v){
        m_fillColor = v.toUInt(); // 假设存储为 uint32_t
    }});

    // 4. 边框属性 (Stroke)
    // 注意：如果 VIEW_ITEM 已经处理了 m_strokeColor，这里可以跳过，
    // 但如果矩形需要独立的边框控制，可以在此添加。
    props.push_back({"边框样式", "边框颜色", m_strokeColor, PROP_TYPE::COLOR, [this](QVariant v){
        m_strokeColor = v.toUInt();
    }});

    // props.push_back({"边框样式", "线型", (int)m_lineStyle, PROP_TYPE::ENUM, [this](QVariant v){
    //     m_lineStyle = static_cast<eda::graphics::LINE_STYLE>(v.toInt());
    // }});

    return props;
}

} // namespace eda::graphics