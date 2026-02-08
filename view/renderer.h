/*
 * renderer.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-08
 * Email: lweijian210@gmail.com
 *
 * Description: RENDERER class for handling drawing operations in SimpleEDA application,
 *              including line, rectangle, circle, arc, and spline drawing functionality.
 *
 * Last Modified: 2026-02-08
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef RENDERER_H
#define RENDERER_H

#include "../include/core/core_basic_types.h"
#include "../include/items/line_view_item.h"
#include "../include/items/item_style.h"
#include <QOpenGLFunctions>
#include <QColor>

class RENDERER : protected QOpenGLFunctions
{
public:
    RENDERER();
    ~RENDERER();

    // Initialize OpenGL functions
    void initialize();

    // Drawing functions
    void draw_line(const POINT2D& start, const POINT2D& end, const QColor& color, float width);
    void draw_line_mm(const POINT2D& start_mm, const POINT2D& end_mm, const QColor& color, float width);
    void draw_line(const POINT2D& start, const POINT2D& end, const eda::graphics::LINE_STYLE_DATA& style);
    void draw_rectangle(const POINT2D& min, const POINT2D& max, const QColor& color, bool fill);
    void draw_circle(const POINT2D& center, float radius, const QColor& color, bool fill);
    void draw_arc(const POINT2D& center, float radius, float start_angle, float end_angle, const QColor& color, bool fill);
    void draw_spline(const std::vector<POINT2D>& points, const QColor& color, float width);

public:
    // Set view parameters for coordinate transformation
    void set_view_parameters(double scale, const POINT2D& offset);
    
    // Set window size for proper orthographic projection
    void set_window_size(int width, int height);
    
    // Begin a new frame with the given view matrix
    void begin_frame(const MATRIX3D& view_matrix);
    
    // Add line to draw
    void add_line(const POINT2D& start, const POINT2D& end, const QColor& color, float width);
    
    // Draw all lines
    void draw_all_lines();

private:
    // Check if OpenGL functions are initialized
    bool is_initialized() const;

private:
    bool m_initialized;
    MATRIX3D m_current_matrix; // Current view matrix
    
    // Window size for proper orthographic projection
    int m_window_width;
    int m_window_height;
    
    // Lines to draw
    std::vector<eda::graphics::LINE_VIEW_ITEM> m_lines;
};

#endif // RENDERER_H
