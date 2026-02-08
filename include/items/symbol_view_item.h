/*
 * symbol_view_item.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Graphics view item class for electronic symbols in SimpleEDA.
 *              Inherits from VIEW_ITEM and provides symbol container functionality.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef SYMBOL_VIEW_ITEM_H
#define SYMBOL_VIEW_ITEM_H

#include "view_item.h"
#include "pin_view_item.h"

// ========== 图形渲染层命名空间 ==========
namespace eda::graphics {

/**
 * @brief 元器件符号视图项（可包含多个子项）
 */
class SYMBOL_VIEW_ITEM : public VIEW_ITEM {
public:
    using Ptr = std::shared_ptr<SYMBOL_VIEW_ITEM>;

    SYMBOL_VIEW_ITEM();
    ~SYMBOL_VIEW_ITEM() override = default;

    std::string getSymbolName() const { return m_symbolName; }
    void setSymbolName(const std::string& name) { m_symbolName = name; }

    std::string getSymbolValue() const { return m_symbolValue; }
    void setSymbolValue(const std::string& value) { m_symbolValue = value; }

    REAL getRotationAngle() const { return m_rotationAngle; }
    void setRotationAngle(REAL angle) { m_rotationAngle = angle; }

    bool isMirrored() const { return m_mirrored; }
    void setMirrored(bool mirrored) { m_mirrored = mirrored; }

    // ===== 子项管理 =====
    void addChild(VIEW_ITEM::Ptr child);
    void removeChild(VIEW_ITEM::Ptr child);
    void clearChildren();
    
    const std::vector<VIEW_ITEM::Ptr>& getChildren() const { return m_children; }
    size_t getChildCount() const { return m_children.size(); }

    // ===== 引脚管理 =====
    void addPin(PIN_VIEW_ITEM::Ptr pin);
    const std::vector<PIN_VIEW_ITEM::Ptr>& getPins() const { return m_pins; }
    PIN_VIEW_ITEM::Ptr getPinByName(const std::string& name) const;
    PIN_VIEW_ITEM::Ptr getPinByNumber(uint32_t number) const;

    POINT2D getBoundingBoxMin() const override;
    POINT2D getBoundingBoxMax() const override;

    void draw(RENDERER& renderer) const override;
    bool containsPoint(const POINT2D& point) const override;
    bool intersectsWithRect(const POINT2D& min, const POINT2D& max) const override;

    void rotate(REAL angle, const POINT2D& center = POINT2D::Zero()) override;
    void scale(REAL factor, const POINT2D& center = POINT2D::Zero()) override;

private:
    std::string m_symbolName;
    std::string m_symbolValue;
    REAL m_rotationAngle = 0.0;
    bool m_mirrored = false;

    std::vector<VIEW_ITEM::Ptr> m_children;
    std::vector<PIN_VIEW_ITEM::Ptr> m_pins;
};

} // namespace eda::graphics

#endif // SYMBOL_VIEW_ITEM_H
