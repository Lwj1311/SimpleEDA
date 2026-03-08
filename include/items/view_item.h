/*
 * view_item.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Base class for all graphics view items in SimpleEDA's view layer,
 *              providing common properties and methods for rendering and interaction.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef VIEW_ITEM_H
#define VIEW_ITEM_H

#include <memory>
#include <vector>
#include <cstdint>
#include <string>
#include <random>
#include <array>
#include "../core/core_basic_types.h"
#include "../core/eda_defs.h"
#include <property_entry.h>
#include <tuple>
#include <cstdint>
#include <string>
#include <compare>
#include <format>

// 前向声明
class RENDERER;

// ========== 图形渲染层命名空间 ==========
namespace eda::graphics {

// UUID结构体定义
// struct KKID {
//     uint64_t data[2]; // 仅占用16字节内存
    
//     bool operator<(const KKID& other) const {
//         return data[0] < other.data[0] || (data[0] == other.data[0] && data[1] < other.data[1]);
//     }
    
//     bool operator==(const KKID& other) const {
//         return data[0] == other.data[0] && data[1] == other.data[1];
//     }
    
//     // 转换为字符串（仅在需要时使用）
//     std::string to_string() const;
// };



struct alignas(16) KKID {
    uint64_t data[2];

    // 1. 自动处理所有比较逻辑
    auto operator<=>(const KKID&) const = default;

    // 2. 现代化的字符串转换
    std::string to_string() const {
        return std::format("{:016x}{:016x}", data[0], data[1]);
    }
};

/**
 * @brief 基础视图项类
 * 所有可显示对象的基类，提供通用的绘制和交互属性
 */
class VIEW_ITEM : public std::enable_shared_from_this<VIEW_ITEM> {
public:
    using Ptr = std::shared_ptr<VIEW_ITEM>;
    using ConstPtr = std::shared_ptr<const VIEW_ITEM>;

    explicit VIEW_ITEM(ITEM_TYPE type = TYPE_NONE);
    virtual ~VIEW_ITEM() = default;

    // ===== 基础属性 =====
    ITEM_TYPE getType() const { return m_itemType; }
    void setType(ITEM_TYPE type) { m_itemType = type; }

    uint32_t getId() const { return m_itemId; }
    void setId(uint32_t id) { m_itemId = id; }

    // ===== UUID 唯一标识 =====
    const KKID& getKkid() const { return m_uuid; }
    std::string getKkidString() const { return m_uuid.to_string(); }
    void generateNewUuid();

    // ===== 状态管理 =====
    unsigned int getState() const { return m_state; }
    void setState(unsigned int state) { m_state = state; }
    
    bool isSelected() const { return (m_state & ST_SELECTED) != 0; }
    void setSelected(bool selected);
    
    bool isHighlighted() const { return (m_state & ST_HIGHLIGHT) != 0; }
    void setHighlighted(bool highlighted);
    
    bool isLocked() const { return (m_state & ST_LOCKED) != 0; }
    void setLocked(bool locked);
    
    bool isVisible() const { return (m_state & ST_VISIBLE) != 0; }
    void setVisible(bool visible);

    // ===== 几何属性 =====
    virtual POINT2D getPosition() const { return m_position; }
    virtual void setPosition(const POINT2D& pos) { m_position = pos; }

    virtual void translate(const VECTOR2D& delta) { m_position += delta; }
    virtual void rotate(REAL angle, const POINT2D& center = POINT2D::Zero());
    virtual void scale(REAL factor, const POINT2D& center = POINT2D::Zero());

    // ===== 边界框 =====
    virtual POINT2D getBoundingBoxMin() const = 0;
    virtual POINT2D getBoundingBoxMax() const = 0;
    
    virtual VECTOR2D getBoundingBoxSize() const {
        return getBoundingBoxMax() - getBoundingBoxMin();
    }

    // ===== 样式属性 =====
    uint32_t getStrokeColor() const { return m_strokeColor; }
    void setStrokeColor(uint32_t color) { m_strokeColor = color; }

    uint32_t getFillColor() const { return m_fillColor; }
    void setFillColor(uint32_t color) { m_fillColor = color; }

    REAL getLineWidth() const { return m_lineWidth; }
    void setLineWidth(REAL width) { m_lineWidth = width; }

    // ===== 颜色转换辅助方法 =====
    COLOR4D strokeColorToColor4D() const {
        uint32_t color = m_strokeColor;
        return COLOR4D(
            ((color >> 16) & 0xFF) / 255.0,  // Red
            ((color >> 8) & 0xFF) / 255.0,   // Green
            (color & 0xFF) / 255.0,          // Blue
            ((color >> 24) & 0xFF) / 255.0   // Alpha
        );
    }

    COLOR4D fillColorToColor4D() const {
        uint32_t color = m_fillColor;
        return COLOR4D(
            ((color >> 16) & 0xFF) / 255.0,  // Red
            ((color >> 8) & 0xFF) / 255.0,   // Green
            (color & 0xFF) / 255.0,          // Blue
            ((color >> 24) & 0xFF) / 255.0   // Alpha
        );
    }

    // ===== 虚函数接口 =====
    virtual void draw(RENDERER& renderer) const = 0;
    virtual bool containsPoint(const POINT2D& point) const = 0;
    virtual bool intersectsWithRect(const POINT2D& min, const POINT2D& max) const = 0;

    virtual bool hitTest(const POINT2D& point, REAL threshold) const;

    // 获取该对象的属性列表，用于填充属性面板
    virtual std::vector<PROPERTY_ENTRY> getProperties()
    {
        std::vector<PROPERTY_ENTRY> props;
        // 公共属性：UUID (只读)
        props.push_back({"身份信息", "UUID", QString::fromStdString(getKkidString()), PROP_TYPE::READ_ONLY, nullptr});

        // 公共属性：线宽
        props.push_back({"样式属性", "线宽", (double)m_lineWidth, PROP_TYPE::NUMBER,
                         [this](QVariant v)
                         { setLineWidth(v.toDouble()); }});

        // 公共属性：描边颜色
        props.push_back({"样式属性", "颜色", m_strokeColor, PROP_TYPE::COLOR,
                         [this](QVariant v)
                         { setStrokeColor(v.toUInt()); }});

        return props;
    }

protected:
    ITEM_TYPE m_itemType = TYPE_NONE;
    uint32_t m_itemId = 0;
    unsigned int m_state = ST_VISIBLE;
    POINT2D m_position = POINT2D::Zero();

    // 样式属性
    uint32_t m_strokeColor = 0x000000FF;  // 黑色
    uint32_t m_fillColor = 0x00000000;    // 透明
    REAL m_lineWidth = 1.0;

    // UUID 唯一标识
    KKID m_uuid;
};

} // namespace eda::graphics

#endif // VIEW_ITEM_H