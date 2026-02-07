/*
 * grid.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Grid class for EDA canvas grid rendering.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef GRID_H
#define GRID_H

#include "../include/core/core_basic_types.h"
#include "../common/config/general_property.h"
#include "../common/settings/manager_json_setting.h"

class Grid
{
public:
    explicit Grid();
    ~Grid();

    // Set grid properties
    void set_scale(double scale);
    void set_offset(const POINT2D& offset);

    // Draw grid
    void draw() const;

private:
    // Grid properties
    double m_scale;
    POINT2D m_offset;

    // Get render config
    const RENDER_CONFIG* get_render_config() const;

    // Calculate grid spacing based on scale
    double calculate_grid_size() const;

    // Calculate visible range
    float calculate_view_size() const;
};

#endif // GRID_H