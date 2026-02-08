/*
 * symbol_view_item.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of SYMBOL_VIEW_ITEM class for symbol container.
 *              Provides functionality for managing child items and pins.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "items/symbol_view_item.h"

namespace eda::graphics {

// ========== SYMBOL_VIEW_ITEM 实现 ==========

SYMBOL_VIEW_ITEM::SYMBOL_VIEW_ITEM()
    : VIEW_ITEM(TYPE_SYMBOL) {
}

void SYMBOL_VIEW_ITEM::addChild(VIEW_ITEM::Ptr child) {
    if (child) {
        m_children.push_back(child);
    }
}

void SYMBOL_VIEW_ITEM::removeChild(VIEW_ITEM::Ptr child) {
    auto it = std::find(m_children.begin(), m_children.end(), child);
    if (it != m_children.end()) {
        m_children.erase(it);
    }
}

void SYMBOL_VIEW_ITEM::clearChildren() {
    m_children.clear();
}

void SYMBOL_VIEW_ITEM::addPin(PIN_VIEW_ITEM::Ptr pin) {
    if (pin) {
        m_pins.push_back(pin);
    }
}

PIN_VIEW_ITEM::Ptr SYMBOL_VIEW_ITEM::getPinByName(const std::string& name) const {
    for (const auto& pin : m_pins) {
        if (pin && pin->getPinName() == name) {
            return pin;
        }
    }
    return nullptr;
}

PIN_VIEW_ITEM::Ptr SYMBOL_VIEW_ITEM::getPinByNumber(uint32_t number) const {
    for (const auto& pin : m_pins) {
        if (pin && pin->getPinNumber() == number) {
            return pin;
        }
    }
    return nullptr;
}

POINT2D SYMBOL_VIEW_ITEM::getBoundingBoxMin() const {
    if (m_children.empty()) {
        return m_position;
    }
    
    POINT2D minPoint = m_children[0]->getBoundingBoxMin();
    for (size_t i = 1; i < m_children.size(); ++i) {
        POINT2D childMin = m_children[i]->getBoundingBoxMin();
        minPoint.x() = std::min(minPoint.x(), childMin.x());
        minPoint.y() = std::min(minPoint.y(), childMin.y());
    }
    
    return minPoint;
}

POINT2D SYMBOL_VIEW_ITEM::getBoundingBoxMax() const {
    if (m_children.empty()) {
        return m_position;
    }
    
    POINT2D maxPoint = m_children[0]->getBoundingBoxMax();
    for (size_t i = 1; i < m_children.size(); ++i) {
        POINT2D childMax = m_children[i]->getBoundingBoxMax();
        maxPoint.x() = std::max(maxPoint.x(), childMax.x());
        maxPoint.y() = std::max(maxPoint.y(), childMax.y());
    }
    
    return maxPoint;
}

void SYMBOL_VIEW_ITEM::draw(RENDERER& renderer) const {
    // 绘制所有子项
    for (const auto& child : m_children) {
        if (child) {
            child->draw(renderer);
        }
    }
    
    // 绘制所有引脚
    for (const auto& pin : m_pins) {
        if (pin) {
            pin->draw(renderer);
        }
    }
}

bool SYMBOL_VIEW_ITEM::containsPoint(const POINT2D& point) const {
    // 检查点是否在任何子项内
    for (const auto& child : m_children) {
        if (child && child->containsPoint(point)) {
            return true;
        }
    }
    
    // 检查点是否在任何引脚内
    for (const auto& pin : m_pins) {
        if (pin && pin->containsPoint(point)) {
            return true;
        }
    }
    
    return false;
}

bool SYMBOL_VIEW_ITEM::intersectsWithRect(const POINT2D& min, const POINT2D& max) const {
    // 检查是否与任何子项的矩形相交
    for (const auto& child : m_children) {
        if (child && child->intersectsWithRect(min, max)) {
            return true;
        }
    }
    
    // 检查是否与任何引脚的矩形相交
    for (const auto& pin : m_pins) {
        if (pin && pin->intersectsWithRect(min, max)) {
            return true;
        }
    }
    
    return false;
}

void SYMBOL_VIEW_ITEM::rotate(REAL angle, const POINT2D& center) {
    VIEW_ITEM::rotate(angle, center);
    m_rotationAngle += angle;
    
    // 旋转所有子项
    for (auto& child : m_children) {
        if (child) {
            child->rotate(angle, center);
        }
    }
    
    // 旋转所有引脚
    for (auto& pin : m_pins) {
        if (pin) {
            pin->rotate(angle, center);
        }
    }
}

void SYMBOL_VIEW_ITEM::scale(REAL factor, const POINT2D& center) {
    VIEW_ITEM::scale(factor, center);
    
    // 缩放所有子项
    for (auto& child : m_children) {
        if (child) {
            child->scale(factor, center);
        }
    }
    
    // 缩放所有引脚
    for (auto& pin : m_pins) {
        if (pin) {
            pin->scale(factor, center);
        }
    }
}

} // namespace eda::graphics
