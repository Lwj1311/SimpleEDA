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

#include <core/core_basic_types.h>
// #include <items/item_style.h>
#include "schematic_scene.h"
#include <QOpenGLFunctions>
#include <QColor>
// #include "../items/item_style.h"
#include "../schematic/items/item_style.h"

class RENDERER : protected QOpenGLFunctions
{
public:
    RENDERER();
    ~RENDERER();

    // Initialize OpenGL functions
    void initialize();

    // Drawing functions
    void draw_line(const POINT2D& start, const POINT2D& end, const QColor& color, float width);
    void draw_line(const POINT2D& start, const POINT2D& end, const eda::graphics::LINE_STYLE_DATA& style);
    
    void draw_rectangle(const POINT2D& min, const POINT2D& max, const QColor& color, bool fill);
    void draw_rectangle( const POINT2D& min, const POINT2D& max, const eda::graphics::RECT_STYLE_DATA& style);
    void draw_rounded_path(double x1, double y1, double x2, double y2, double r, bool fill);
    
    void draw_circle(const POINT2D& center, float radius, const QColor& color, bool fill);
    
    void draw_arc(const POINT2D& center, float radius, float start_angle, float end_angle, const QColor& color, bool fill);
    
    void draw_spline(const std::vector<POINT2D>& points, const QColor& color, float width);
    
    void draw_point(const POINT2D& pos, double size, uint32_t color);
    void draw_point(const POINT2D& pos, const eda::graphics::POINT_SHAPE_DATA& style);

public:
    // Set view parameters for coordinate transformation
    // void set_view_parameters(double scale, const POINT2D& offset);
    
    // Set window size for proper orthographic projection
    void set_window_size(int width, int height);
    
    // Begin a new frame with the given view matrix
    void begin_frame(const MATRIX3D& view_matrix);
    
    // Render a scene with viewport culling
    void render_scene(eda::core::SCHEMATIC_SCENE* scene, const RECT_BOX& viewport);

private:
    // Check if OpenGL functions are initialized
    bool is_initialized() const;

private:
    bool m_initialized;
    // MATRIX3D m_current_matrix; // Current view matrix
    
    // Window size for proper orthographic projection
    // int m_window_width;
    // int m_window_height;
    POINT2D m_screenSize;
};

#endif // RENDERER_H
