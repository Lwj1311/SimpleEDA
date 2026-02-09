/*
 * view_item.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-09
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of VIEW_ITEM class for SimpleEDA application.
 *              Provides common properties and methods for all view items.
 *
 * Last Modified: 2026-02-09
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "view_item.h"
#include <sstream>
#include <iomanip>

namespace eda {
namespace graphics {

// 生成随机UUID的辅助函数
UUID generate_uuid() {
    static thread_local std::random_device rd;
    static thread_local std::mt19937 gen(rd());
    static thread_local std::uniform_int_distribution<uint64_t> dist(0, 0xFFFFFFFFFFFFFFFF);
    
    UUID uuid;
    uuid.data[0] = dist(gen);
    uuid.data[1] = dist(gen);
    return uuid;
}

// UUID转换为字符串的方法
std::string UUID::to_string() const {
    const char* v = "0123456789abcdef";
    std::string res(36, '-');
    
    // 填充前8位
    for (int i = 0; i < 8; i++) {
        res[i] = v[(data[0] >> ((7 - i) * 4)) & 0x0F];
    }
    
    // 填充接下来的4位
    for (int i = 0; i < 4; i++) {
        res[i + 9] = v[(data[0] >> ((3 - i) * 4)) & 0x0F];
    }
    
    // 填充接下来的4位
    for (int i = 0; i < 4; i++) {
        res[i + 14] = v[(data[1] >> ((7 - i) * 4)) & 0x0F];
    }
    
    // 填充接下来的4位
    for (int i = 0; i < 4; i++) {
        res[i + 19] = v[(data[1] >> ((3 - i) * 4)) & 0x0F];
    }
    
    // 填充最后12位
    for (int i = 0; i < 12; i++) {
        res[i + 24] = v[(data[1] >> ((11 - i) * 4)) & 0x0F];
    }
    
    return res;
}



VIEW_ITEM::VIEW_ITEM(ITEM_TYPE type)
    : m_itemType(type)
    , m_itemId(0)
    , m_state(ST_VISIBLE)
    , m_position(POINT2D::Zero())
    , m_strokeColor(0x000000FF)
    , m_fillColor(0x00000000)
    , m_lineWidth(1.0)
    , m_uuid(generate_uuid())
{
}

void VIEW_ITEM::setSelected(bool selected)
{
    if (selected) {
        m_state |= ST_SELECTED;
    } else {
        m_state &= ~ST_SELECTED;
    }
}

void VIEW_ITEM::setHighlighted(bool highlighted)
{
    if (highlighted) {
        m_state |= ST_HIGHLIGHT;
    } else {
        m_state &= ~ST_HIGHLIGHT;
    }
}

void VIEW_ITEM::setLocked(bool locked)
{
    if (locked) {
        m_state |= ST_LOCKED;
    } else {
        m_state &= ~ST_LOCKED;
    }
}

void VIEW_ITEM::setVisible(bool visible)
{
    if (visible) {
        m_state |= ST_VISIBLE;
    } else {
        m_state &= ~ST_VISIBLE;
    }
}

void VIEW_ITEM::rotate(REAL angle, const POINT2D& center)
{
    // Translate to origin, rotate, then translate back
    POINT2D translated = m_position - center;
    REAL cos_angle = cos(angle);
    REAL sin_angle = sin(angle);
    POINT2D rotated(translated.x() * cos_angle - translated.y() * sin_angle,
                    translated.x() * sin_angle + translated.y() * cos_angle);
    m_position = rotated + center;
}

void VIEW_ITEM::scale(REAL factor, const POINT2D& center)
{
    // Translate to origin, scale, then translate back
    POINT2D translated = m_position - center;
    POINT2D scaled = translated * factor;
    m_position = scaled + center;
}

void VIEW_ITEM::generateNewUuid()
{
    m_uuid = generate_uuid();
}

} // namespace graphics
} // namespace eda