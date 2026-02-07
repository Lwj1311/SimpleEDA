/*
 * view_manager.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of ViewManager class for handling view operations like pan, zoom, and view transformations.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "view_manager.h"

VIEW_MANAGER::VIEW_MANAGER()
    : m_scale(1.0)
    , m_offset(POINT2D(0.0, 0.0))
{
}

VIEW_MANAGER::~VIEW_MANAGER()
{
}

void VIEW_MANAGER::zoom_in()
{
    m_scale *= 1.2;
    
    // Clamp to maximum scale
    if (m_scale > m_max_scale) {
        m_scale = m_max_scale;
    }
}

void VIEW_MANAGER::zoom_out()
{
    m_scale /= 1.2;
    
    // Clamp to minimum scale
    if (m_scale < m_min_scale) {
        m_scale = m_min_scale;
    }
}

void VIEW_MANAGER::reset_view()
{
    m_scale = 1.0;
    m_offset = POINT2D(0.0, 0.0);
}

void VIEW_MANAGER::pan(const POINT2D& delta)
{
    m_offset += delta;
}

double VIEW_MANAGER::get_scale() const
{
    return m_scale;
}

POINT2D VIEW_MANAGER::get_offset() const
{
    return m_offset;
}

void VIEW_MANAGER::set_scale(double scale)
{
    m_scale = scale;
    
    // Clamp to valid range
    if (m_scale < m_min_scale) {
        m_scale = m_min_scale;
    } else if (m_scale > m_max_scale) {
        m_scale = m_max_scale;
    }
}

void VIEW_MANAGER::set_offset(const POINT2D& offset)
{
    m_offset = offset;
}


