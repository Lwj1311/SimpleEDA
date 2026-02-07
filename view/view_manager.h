/*
 * view_manager.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: ViewManager class for handling view operations like pan, zoom, and view transformations.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef VIEW_MANAGER_H
#define VIEW_MANAGER_H

#include "../include/core/core_basic_types.h"

class VIEW_MANAGER
{
public:
    explicit VIEW_MANAGER();
    ~VIEW_MANAGER();

    // View manipulation functions
    void zoom_in();
    void zoom_out();
    void reset_view();
    void pan(const POINT2D& delta);

    // Getter functions
    double get_scale() const;
    POINT2D get_offset() const;

    // Setter functions
    void set_scale(double scale);
    void set_offset(const POINT2D& offset);

private:
    // View properties
    double m_scale;
    POINT2D m_offset;

    // View limits
    const double m_min_scale = 0.1;
    const double m_max_scale = 10.0;
};

#endif // VIEW_MANAGER_H
