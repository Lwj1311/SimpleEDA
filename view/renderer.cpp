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
#include <QScreen>
#include <QGuiApplication>
#include "log/log_manager.h"
#include "units.h"
#include "../schematic/items/view_item.h"

RENDERER::RENDERER()
    : m_initialized(false)
    // , m_current_matrix(MATRIX3D::Identity())
    // , m_window_width(0)
    // , m_window_height(0)
{
    // Get current screen resolution
    QScreen *screen = QGuiApplication::primaryScreen();
    if (screen) {
        QRect screenGeometry = screen->geometry();
        m_screenSize.x() = screenGeometry.width();
        m_screenSize.y() = screenGeometry.height();
    } else {
        // Default values if no screen found
        m_screenSize.x() = 800;
        m_screenSize.y() = 600;
    }
}

RENDERER::~RENDERER()
{}

void RENDERER::initialize()
{
    if (!m_initialized) {
        // LOG_INFO("Initializing OpenGL functions in RENDERER");
        initializeOpenGLFunctions();
        
        // 启用混合和抗锯齿
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        
        // 启用线平滑和点平滑（抗锯齿）
        glEnable(GL_LINE_SMOOTH);
        glEnable(GL_POINT_SMOOTH);
        
        // 设置线宽
        glLineWidth(1.0f);
        
        m_initialized = true;
        // LOG_INFO("OpenGL functions initialized successfully in RENDERER");
    } else {
        // LOG_INFO("OpenGL functions already initialized in RENDERER");
    }
}

bool RENDERER::is_initialized() const
{
    return m_initialized;
}

// void RENDERER::set_view_parameters(double scale, const POINT2D& offset)
// {
//     // Create a view matrix from scale and offset
//     Eigen::Transform<REAL, 2, Eigen::Affine> t;
//     t = Eigen::Translation<REAL, 2>(offset) * Eigen::Scaling(scale);
//     m_current_matrix = t.matrix();
// }

void RENDERER::set_window_size(int width, int height)
{
    // m_window_width = width;
    // m_window_height = height;
    m_screenSize.x() = width;
    m_screenSize.y() = height;
}

void RENDERER::begin_frame(const MATRIX3D& view_matrix)
{
    // LOG_INFO("Beginning new frame with view matrix");
    
    if (!is_initialized()) {
        LOG_INFO("RENDERER not initialized, skipping begin_frame");
        return;
    }
    
    // m_current_matrix = view_matrix;
    
    // Save current OpenGL state
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    
    // Set up projection matrix
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();

    glOrtho(0, (GLint)m_screenSize.x(), 0, (GLint)m_screenSize.y(), -1.0f, 1.0f);

    // Set up modelview matrix
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    
    // 将 Eigen 的 3x3 矩阵转换为 OpenGL 的 4x4 矩阵
    // Eigen 的矩阵默认就是列优先存储，可以直接用 .data()
    GLdouble m44[16] = {
        view_matrix(0,0), view_matrix(1,0), 0, view_matrix(2,0),
        view_matrix(0,1), view_matrix(1,1), 0, view_matrix(2,1),
        0,                0,                1, 0,
        view_matrix(0,2), view_matrix(1,2), 0, view_matrix(2,2)
    };
    
    glLoadMatrixd(m44);
    
    // Enable necessary OpenGL states
    glEnable(GL_BLEND);
    glEnable(GL_LINE_SMOOTH);
    glEnable(GL_POINT_SMOOTH);
    
    LOG_INFO("Frame setup completed with matrix transformations");
}



void RENDERER::render_scene(eda::core::SCHEMATIC_SCENE* scene, const RECT_BOX& viewport)
{
    LOG_INFO("Rendering scene with viewport culling");
    if (!is_initialized()) {
        LOG_INFO("RENDERER not initialized, skipping render_scene");
        return;
    }
    
    if (!scene) {
        LOG_INFO("Scene is null, skipping render_scene");
        return;
    }

    // 1. 空间查询：只获取当前视口（viewport）内的图元
    std::vector<std::shared_ptr<eda::graphics::VIEW_ITEM>> visible_items;
    scene->query_visible_items(viewport, visible_items);

    // LOG_INFO(QString("Number of visible items: %1").arg(visible_items.size()).toStdString());

    // 2. 遍历并渲染
    for (auto& item : visible_items) {
        // 调用 VIEW_ITEM 的 draw 方法进行渲染
        item->draw(*this);
    }
    
    // LOG_INFO("Finished rendering scene");
    
    // 恢复 OpenGL 状态
    glPopAttrib();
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

    // 将内部单位转换为物理单位（mm）
    double start_x = Units::internal_to_mm(start.x());
    double start_y = Units::internal_to_mm(start.y());
    double end_x = Units::internal_to_mm(end.x());
    double end_y = Units::internal_to_mm(end.y());

    // 使用转换后的物理单位绘制直线
    // LOG_INFO(QString("Drawing line from (%1, %2) to (%3, %4)").arg(start_x).arg(start_y).arg(end_x).arg(end_y).toStdString());
    glBegin(GL_LINES);
    glVertex2d(start_x, start_y);
    glVertex2d(end_x, end_y);
    glEnd();

    // Reset line width
    glLineWidth(1.0f);
    LOG_INFO("Finished drawing line in RENDERER");
}

// Draw line with style
void RENDERER::draw_line(const POINT2D& start, const POINT2D& end, const eda::graphics::LINE_STYLE_DATA& style)
{
    // LOG_INFO("Drawing line with style in RENDERER");
    if (!is_initialized()) {
        // LOG_INFO("RENDERER not initialized, skipping draw_line");
        return;
    }

    // Save current OpenGL state
    glPushAttrib(GL_LIGHTING_BIT | GL_LINE_BIT | GL_COLOR_BUFFER_BIT);

    // Set line width
    glLineWidth(style.width);
    // LOG_INFO(QString("Set line width to: %1").arg(style.width).toStdString());

    // Set color
    glColor4f(style.color(0), style.color(1), style.color(2), style.color(3));
    // LOG_INFO(QString("Set line color to: (%1, %2, %3, %4)").arg(style.color(0)).arg(style.color(1)).arg(style.color(2)).arg(style.color(3)).toStdString());

    // Line cap style is not supported in basic OpenGL line drawing
    // This would require more advanced shader-based implementation
    // LOG_INFO(QString("Line cap style: %1").arg(static_cast<int>(style.cap)).toStdString());

    // Set line style (stipple pattern for dashed/dotted lines)
    switch (style.style) {
    case eda::graphics::LINE_STYLE::Solid:
        glDisable(GL_LINE_STIPPLE);
        // LOG_INFO("Set line style to: Solid");
        break;
    case eda::graphics::LINE_STYLE::Dashed:
        glEnable(GL_LINE_STIPPLE);
        glLineStipple(1, 0x00FF); // Dashed pattern
        // LOG_INFO("Set line style to: Dashed");
        break;
    case eda::graphics::LINE_STYLE::Dotted:
        glEnable(GL_LINE_STIPPLE);
        glLineStipple(1, 0x0101); // Dotted pattern
        // LOG_INFO("Set line style to: Dotted");
        break;
    default:
        glDisable(GL_LINE_STIPPLE);
        // LOG_INFO("Set line style to: Solid (default)");
        break;
    }

    // 将内部单位转换为物理单位（mm）
    double start_x = Units::internal_to_mm(start.x());
    double start_y = Units::internal_to_mm(start.y());
    double end_x = Units::internal_to_mm(end.x());
    double end_y = Units::internal_to_mm(end.y());

    // 使用转换后的物理单位绘制直线
    // LOG_INFO(QString("Drawing line from (%1, %2) to (%3, %4)").arg(start_x).arg(start_y).arg(end_x).arg(end_y).toStdString());
    glBegin(GL_LINES);
    glVertex2d(start_x, start_y);
    glVertex2d(end_x, end_y);
    glEnd();

    // Reset line properties
    glLineWidth(1.0f);
    glDisable(GL_LINE_STIPPLE);
    
    // Restore OpenGL state
    glPopAttrib();
    
    // LOG_INFO("Finished drawing line with style in RENDERER");
}

void RENDERER::draw_rectangle(const POINT2D& min, const POINT2D& max, const eda::graphics::RECT_STYLE_DATA& style)
{
    if (!is_initialized()) return;

    // 1. 坐标单位转换
    double x1 = Units::internal_to_mm(min.x());
    double y1 = Units::internal_to_mm(min.y());
    double x2 = Units::internal_to_mm(max.x());
    double y2 = Units::internal_to_mm(max.y());

    // 确保 x1 < x2, y1 < y2
    if (x1 > x2) std::swap(x1, x2);
    if (y1 > y2) std::swap(y1, y2);

    // 2. 绘制填充层 (Fill)
    if (style.fillStyle == eda::graphics::FILL_STYLE::Solid)
    {
        glColor4dv(style.fillColor.data()); // 假设 COLOR4D 是 Eigen 类型或有 data() 方法
        
        if (style.cornerRadius > 0.001) {
            draw_rounded_path(x1, y1, x2, y2, style.cornerRadius, true);
        } else {
            glBegin(GL_QUADS);
                glVertex2d(x1, y1);
                glVertex2d(x2, y1);
                glVertex2d(x2, y2);
                glVertex2d(x1, y2);
            glEnd();
        }
    }

    // 3. 绘制边框层 (Stroke)
    if (style.strokeWidth > 0 && style.strokeColor(3) > 0)
    {
        glLineWidth((float)style.strokeWidth);
        glColor4dv(style.strokeColor.data());
        
        // 如果有虚线需求，需在此开启 glLineStipple
        
        if (style.cornerRadius > 0.001) {
            draw_rounded_path(x1, y1, x2, y2, style.cornerRadius, false);
        } else {
            glBegin(GL_LINE_LOOP);
                glVertex2d(x1, y1);
                glVertex2d(x2, y1);
                glVertex2d(x2, y2);
                glVertex2d(x1, y2);
            glEnd();
        }
        
        glLineWidth(1.0f); // 恢复默认线宽
    }
}

/**
 * 绘制圆角矩形路径
 * @param fill 为 true 时使用 GL_POLYGON，为 false 时使用 GL_LINE_LOOP
 */
void RENDERER::draw_rounded_path(double x1, double y1, double x2, double y2, double r, bool fill)
{
    const int segments = 16; // 每个角的细分数
    glBegin(fill ? GL_POLYGON : GL_LINE_LOOP);
    
    auto draw_arc = [&](double cx, double cy, double start_angle) {
        for (int i = 0; i <= segments; ++i) {
            double angle = start_angle + (i * M_PI / 2.0 / segments);
            glVertex2d(cx + r * cos(angle), cy + r * sin(angle));
        }
    };

    // 右上角, 左上角, 左下角, 右下角 (逆时针顺序)
    draw_arc(x2 - r, y2 - r, 0);          // 0° to 90°
    draw_arc(x1 + r, y2 - r, M_PI/2.0);   // 90° to 180°
    draw_arc(x1 + r, y1 + r, M_PI);       // 180° to 270°
    draw_arc(x2 - r, y1 + r, 3.0*M_PI/2.0); // 270° to 360°
    
    glEnd();
}

void RENDERER::draw_rectangle(const POINT2D& min, const POINT2D& max, const QColor& color, bool fill)
{
    if (!is_initialized()) {
        return;
    }

    // Set color
    glColor4f(color.redF(), color.greenF(), color.blueF(), color.alphaF());


    double min_x = Units::internal_to_mm(min.x());
    double min_y = Units::internal_to_mm(min.y());
    double max_x = Units::internal_to_mm(max.x());
    double max_y = Units::internal_to_mm(max.y());


    if (fill) {
        // Draw filled rectangle
        glBegin(GL_QUADS);
        // glVertex2f(min_x, min_y);
        // glVertex2f(max.x(), min.y());
        // glVertex2f(max.x(), max.y());
        // glVertex2f(min.x(), max.y());
        // glEnd();
    } else {
        // Draw outlined rectangle
        glBegin(GL_LINE_LOOP);
        // glVertex2f(min_x, min_y);
        // glVertex2f(max_x, min_y);
        // glVertex2f(max_x, max_y);
        // glVertex2f(min_x, max_y);
        // glEnd();
    }

            glVertex2f(min_x, min_y);
        glVertex2f(max_x, min_y);
        glVertex2f(max_x, max_y);
        glVertex2f(min_x, max_y);
        glEnd();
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

void RENDERER::draw_point(const POINT2D& pos, double size, uint32_t color)
{
    if (!is_initialized()) {
        return;
    }

    // Set point size
    glPointSize(static_cast<float>(size));

    // Extract color components from uint32_t
    float r = ((color >> 24) & 0xFF) / 255.0f;
    float g = ((color >> 16) & 0xFF) / 255.0f;
    float b = ((color >> 8) & 0xFF) / 255.0f;
    float a = (color & 0xFF) / 255.0f;

    // Set color
    glColor4f(r, g, b, a);

    // 将内部单位转换为物理单位（mm）
    double x = Units::internal_to_mm(pos.x());
    double y = Units::internal_to_mm(pos.y());

    // Draw point
    glBegin(GL_POINTS);
    glVertex2d(x, y);
    glEnd();

    // Reset point size
    glPointSize(1.0f);
}

void RENDERER::draw_point(const POINT2D& pos, const eda::graphics::POINT_SHAPE_DATA& style)
{
    if (!is_initialized()) {
        return;
    }

    // Extract color components from COLOR4D
    COLOR4D color = style.color;
    float r = static_cast<float>(color(0));
    float g = static_cast<float>(color(1));
    float b = static_cast<float>(color(2));
    float a = static_cast<float>(color(3));

    // Set color
    glColor4f(r, g, b, a);

    // 将内部单位转换为物理单位（mm）
    double x = Units::internal_to_mm(pos.x());
    double y = Units::internal_to_mm(pos.y());
    double size = style.size;

    // Draw point based on style
    switch (style.shape) {
    case eda::graphics::POINT_SHAPE::Circle:
        // Draw circle point
        draw_circle(POINT2D(x, y), static_cast<float>(size / 2.0), QColor(r * 255, g * 255, b * 255, a * 255), true);
        break;
    case eda::graphics::POINT_SHAPE::Square:
        // Draw square point
        draw_rectangle(
            POINT2D(x - size / 2.0, y - size / 2.0),
            POINT2D(x + size / 2.0, y + size / 2.0),
            QColor(r * 255, g * 255, b * 255, a * 255),
            true
        );
        break;
    case eda::graphics::POINT_SHAPE::Cross:
        // Draw cross point
        glLineWidth(1.0f);
        glBegin(GL_LINES);
        glVertex2d(x - size / 2.0, y);
        glVertex2d(x + size / 2.0, y);
        glVertex2d(x, y - size / 2.0);
        glVertex2d(x, y + size / 2.0);
        glEnd();
        break;
    default:
        // Default to circle point
        draw_circle(POINT2D(x, y), static_cast<float>(size / 2.0), QColor(r * 255, g * 255, b * 255, a * 255), true);
        break;
    }
}
