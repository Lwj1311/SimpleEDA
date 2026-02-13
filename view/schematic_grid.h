/*
 * grid.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Grid class for EDA canvas grid rendering.
 *
 * Last Modified: 2026-02-08
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef SCHEMATIC_GRID_H
#define SCHEMATIC_GRID_H

#include <core/core_basic_types.h>
#include "config/general_property.h"
#include "settings/manager_json_setting.h"

class SCHEMATIC_GRID
{
public:
    explicit SCHEMATIC_GRID();
    ~SCHEMATIC_GRID();

    // Set grid properties
    void set_scale(double scale);
    void set_offset(const POINT2D& offset);
    void set_view_matrix(const MATRIX3D& view_matrix);

    // Draw grid
    void draw() const;

private:
    // Grid properties
    double m_scale;
    POINT2D m_offset;
    MATRIX3D m_view_matrix;

    // Get render config
    const RENDER_CONFIG* get_render_config() const;

    // // Calculate grid spacing based on scale
    // double calculate_grid_size() const;

    // // Calculate visible range
    // float calculate_view_size() const;

    POINT2D m_screenSize; // 屏幕尺寸
};

#endif // SCHEMATIC_GRID_H