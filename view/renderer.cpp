/*
 * renderer.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-08
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of RENDERER class for handling drawing operations
 *              in SimpleEDA application.
 *
 * Last Modified: 2026-02-08
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "renderer.h"
#include <QOpenGLFunctions_3_3_Core>
#include "log/log_manager.h"
#include "units.h"

RENDERER::RENDERER()
    : m_initialized(false)
    , m_scale(1.0)
    , m_offset(0.0, 0.0)
{}

RENDERER::~RENDERER()
{}

void RENDERER::initialize()
{
    if (!m_initialized) {
        LOG_INFO("Initializing OpenGL functions in RENDERER");
        initializeOpenGLFunctions();
        m_initialized = true;
        LOG_INFO("OpenGL functions initialized successfully in RENDERER");
    } else {
        LOG_INFO("OpenGL functions already initialized in RENDERER");
    }
}

bool RENDERER::is_initialized() const
{
    return m_initialized;
}

void RENDERER::set_view_parameters(double scale, const POINT2D& offset)
{
    m_scale = scale;
    m_offset = offset;
}

void RENDERER::begin_frame(double scale, const POINT2D& offset)
{
    LOG_INFO("Beginning new frame with scale: " + QString::number(scale).toStdString() + ", offset: (" + QString::number(offset.x()).toStdString() + ", " + QString::number(offset.y()).toStdString() + ")");
    
    if (!is_initialized()) {
        LOG_INFO("RENDERER not initialized, skipping begin_frame");
        return;
    }
    
    // Set up projection matrix
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    // 这里设置正交投影，直接将逻辑世界坐标映射到屏幕
    // 假设窗口宽高为 w, h
    // glOrtho(...);
    
    // Set up modelview matrix
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    
    // Apply translation and scaling
    glTranslated(offset.x(), offset.y(), 0.0);
    glScaled(scale, scale, 1.0);
    
    LOG_INFO("Frame setup completed with matrix transformations");
}

POINT2D RENDERER::world_to_screen(const POINT2D& point) const
{
    // Apply scaling and offset transformation
    return POINT2D(
        point.x() * m_scale + m_offset.x(),
        point.y() * m_scale + m_offset.y()
    );
}

void RENDERER::add_line(const POINT2D& start, const POINT2D& end, const QColor& color, float width)
{
    LOG_INFO("Adding line to RENDERER");
    LOG_INFO(QString("Line start: (%1, %2), end: (%3, %4), color: %5, width: %6").arg(start.x()).arg(start.y()).arg(end.x()).arg(end.y()).arg(color.name()).arg(width).toStdString());
    eda::graphics::LINE_VIEW_ITEM line_item;
    line_item.setLineEndpoints(start, end);
    line_item.setStrokeColor(color.rgba());
    line_item.setLineWidth(width);
    m_lines.push_back(line_item);
    LOG_INFO(QString("Number of lines in RENDERER: %1").arg(m_lines.size()).toStdString());
}

void RENDERER::draw_all_lines()
{
    LOG_INFO("Drawing all lines in RENDERER");
    if (!is_initialized()) {
        LOG_INFO("RENDERER not initialized, skipping draw_all_lines");
        return;
    }
    LOG_INFO(QString("Number of lines to draw: %1").arg(m_lines.size()).toStdString());
    for (const eda::graphics::LINE_VIEW_ITEM& line_item : m_lines) {
        line_item.draw(*this);
    }
    LOG_INFO("Finished drawing all lines in RENDERER");
}

void RENDERER::draw_line(const POINT2D& start, const POINT2D& end, const QColor& color, float width)
{
    LOG_INFO("Drawing line in RENDERER");
    if (!is_initialized()) {
        LOG_INFO("RENDERER not initialized, skipping draw_line");
        return;
    }

    // Set line width
    glLineWidth(width);
    LOG_INFO(QString("Set line width to: %1").arg(width).toStdString());

    // Set color
    glColor4f(color.redF(), color.greenF(), color.blueF(), color.alphaF());
    LOG_INFO(QString("Set line color to: %1").arg(color.name()).toStdString());

    // Convert internal units to physical units (mm) for rendering
    // This ensures compatibility with the orthographic projection setup
    double start_x_mm = Units::internal_to_mm(start.x());
    double start_y_mm = Units::internal_to_mm(start.y());
    double end_x_mm = Units::internal_to_mm(end.x());
    double end_y_mm = Units::internal_to_mm(end.y());

    // Draw line using physical units (OpenGL will handle transformation via matrices)
    LOG_INFO(QString("Drawing line from (%1, %2) to (%3, %4)").arg(start_x_mm).arg(start_y_mm).arg(end_x_mm).arg(end_y_mm).toStdString());
    glBegin(GL_LINES);
    glVertex2d(start_x_mm, start_y_mm);
    glVertex2d(end_x_mm, end_y_mm);
    glEnd();

    // Reset line width
    glLineWidth(1.0f);
    LOG_INFO("Finished drawing line in RENDERER");
}

// Draw line using physical units (mm)
void RENDERER::draw_line_mm(const POINT2D& start_mm, const POINT2D& end_mm, const QColor& color, float width)
{
    LOG_INFO("Drawing line in millimeters");
    // Convert physical units (mm) to internal units
    POINT2D start_internal(Units::mm_to_internal(start_mm.x()), Units::mm_to_internal(start_mm.y()));
    POINT2D end_internal(Units::mm_to_internal(end_mm.x()), Units::mm_to_internal(end_mm.y()));
    
    // Draw line using internal units
    draw_line(start_internal, end_internal, color, width);
    LOG_INFO("Finished drawing line in millimeters");
}

// Draw line with style
void RENDERER::draw_line(const POINT2D& start, const POINT2D& end, const eda::graphics::LINE_STYLE_DATA& style)
{
    LOG_INFO("Drawing line with style in RENDERER");
    if (!is_initialized()) {
        LOG_INFO("RENDERER not initialized, skipping draw_line");
        return;
    }

    // Set line width
    glLineWidth(style.width);
    LOG_INFO(QString("Set line width to: %1").arg(style.width).toStdString());

    // Set color
    glColor4f(style.color(0), style.color(1), style.color(2), style.color(3));
    LOG_INFO(QString("Set line color to: (%1, %2, %3, %4)").arg(style.color(0)).arg(style.color(1)).arg(style.color(2)).arg(style.color(3)).toStdString());

    // Line cap style is not supported in basic OpenGL line drawing
    // This would require more advanced shader-based implementation
    LOG_INFO(QString("Line cap style: %1").arg(static_cast<int>(style.cap)).toStdString());

    // Set line style (stipple pattern for dashed/dotted lines)
    switch (style.style) {
    case eda::graphics::LINE_STYLE::Solid:
        glDisable(GL_LINE_STIPPLE);
        LOG_INFO("Set line style to: Solid");
        break;
    case eda::graphics::LINE_STYLE::Dashed:
        glEnable(GL_LINE_STIPPLE);
        glLineStipple(1, 0x00FF); // Dashed pattern
        LOG_INFO("Set line style to: Dashed");
        break;
    case eda::graphics::LINE_STYLE::Dotted:
        glEnable(GL_LINE_STIPPLE);
        glLineStipple(1, 0x0101); // Dotted pattern
        LOG_INFO("Set line style to: Dotted");
        break;
    default:
        glDisable(GL_LINE_STIPPLE);
        LOG_INFO("Set line style to: Solid (default)");
        break;
    }

    // Convert internal units to physical units (mm) for rendering
    // This ensures compatibility with the orthographic projection setup
    double start_x_mm = Units::internal_to_mm(start.x());
    double start_y_mm = Units::internal_to_mm(start.y());
    double end_x_mm = Units::internal_to_mm(end.x());
    double end_y_mm = Units::internal_to_mm(end.y());

    // Draw line using physical units (OpenGL will handle transformation via matrices)
    LOG_INFO(QString("Drawing line from (%1, %2) to (%3, %4)").arg(start_x_mm).arg(start_y_mm).arg(end_x_mm).arg(end_y_mm).toStdString());
    glBegin(GL_LINES);
    glVertex2d(start_x_mm, start_y_mm);
    glVertex2d(end_x_mm, end_y_mm);
    glEnd();

    // Reset line properties
    glLineWidth(1.0f);
    glDisable(GL_LINE_STIPPLE);
    LOG_INFO("Finished drawing line with style in RENDERER");
}

void RENDERER::draw_rectangle(const POINT2D& min, const POINT2D& max, const QColor& color, bool fill)
{
    if (!is_initialized()) {
        return;
    }

    // Set color
    glColor4f(color.redF(), color.greenF(), color.blueF(), color.alphaF());

    if (fill) {
        // Draw filled rectangle
        glBegin(GL_QUADS);
        glVertex2f(min.x(), min.y());
        glVertex2f(max.x(), min.y());
        glVertex2f(max.x(), max.y());
        glVertex2f(min.x(), max.y());
        glEnd();
    } else {
        // Draw outlined rectangle
        glBegin(GL_LINE_LOOP);
        glVertex2f(min.x(), min.y());
        glVertex2f(max.x(), min.y());
        glVertex2f(max.x(), max.y());
        glVertex2f(min.x(), max.y());
        glEnd();
    }
}

void RENDERER::draw_circle(const POINT2D& center, float radius, const QColor& color, bool fill)
{
    if (!is_initialized()) {
        return;
    }

    // Set color
    glColor4f(color.redF(), color.greenF(), color.blueF(), color.alphaF());

    const int segments = 36; // Number of segments to draw the circle
    const float step = 2.0f * M_PI / segments;

    if (fill) {
        // Draw filled circle
        glBegin(GL_POLYGON);
        for (int i = 0; i < segments; ++i) {
            float angle = i * step;
            float x = center.x() + radius * cos(angle);
            float y = center.y() + radius * sin(angle);
            glVertex2f(x, y);
        }
        glEnd();
    } else {
        // Draw outlined circle
        glBegin(GL_LINE_LOOP);
        for (int i = 0; i < segments; ++i) {
            float angle = i * step;
            float x = center.x() + radius * cos(angle);
            float y = center.y() + radius * sin(angle);
            glVertex2f(x, y);
        }
        glEnd();
    }
}

void RENDERER::draw_arc(const POINT2D& center, float radius, float start_angle, float end_angle, const QColor& color, bool fill)
{
    if (!is_initialized()) {
        return;
    }

    // Set color
    glColor4f(color.redF(), color.greenF(), color.blueF(), color.alphaF());

    const int segments = 36; // Number of segments to draw the arc
    const float step = (end_angle - start_angle) / segments;

    if (fill) {
        // Draw filled arc
        glBegin(GL_POLYGON);
        glVertex2f(center.x(), center.y()); // Center point
        for (int i = 0; i <= segments; ++i) {
            float angle = start_angle + i * step;
            float x = center.x() + radius * cos(angle);
            float y = center.y() + radius * sin(angle);
            glVertex2f(x, y);
        }
        glEnd();
    } else {
        // Draw outlined arc
        glBegin(GL_LINE_STRIP);
        for (int i = 0; i <= segments; ++i) {
            float angle = start_angle + i * step;
            float x = center.x() + radius * cos(angle);
            float y = center.y() + radius * sin(angle);
            glVertex2f(x, y);
        }
        glEnd();

        // Draw radius lines
        glBegin(GL_LINES);
        glVertex2f(center.x(), center.y());
        glVertex2f(center.x() + radius * cos(start_angle), center.y() + radius * sin(start_angle));
        glVertex2f(center.x(), center.y());
        glVertex2f(center.x() + radius * cos(end_angle), center.y() + radius * sin(end_angle));
        glEnd();
    }
}

void RENDERER::draw_spline(const std::vector<POINT2D>& points, const QColor& color, float width)
{
    if (!is_initialized() || points.size() < 2) {
        return;
    }

    // Set line width
    glLineWidth(width);

    // Set color
    glColor4f(color.redF(), color.greenF(), color.blueF(), color.alphaF());

    // Draw spline using line segments
    // For a more advanced implementation, use Bezier curves or Catmull-Rom splines
    glBegin(GL_LINE_STRIP);
    for (const auto& point : points) {
        glVertex2f(point.x(), point.y());
    }
    glEnd();

    // Reset line width
    glLineWidth(1.0f);
}
