/*
 * canvas.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of Canvas class for EDA drawing area with light warm color background and canvas-related functionality.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "canvas.h"
#include "schematic_grid.h"
#include "../schematic/schematic_context.h"
#include <QMouseEvent>
#include <QWheelEvent>

CANVAS_SHOW::CANVAS_SHOW(QWidget *parent) : QOpenGLWidget(parent)
    , m_scale(1.0)
    , m_offset(POINT2D(0.0, 0.0))
    , m_is_panning(false)
    , m_context(nullptr)
    , m_grid(new SCHEMATIC_GRID())
{
    setObjectName("canvas");
    setMouseTracking(true);
}

CANVAS_SHOW::~CANVAS_SHOW()
{
    delete m_grid;
}

void CANVAS_SHOW::set_view_parameters(double scale, const POINT2D& offset)
{
    m_scale = scale;
    m_offset = offset;
}

void CANVAS_SHOW::set_schematic_context(SCHEMATIC_CONTEXT* context)
{
    m_context = context;
}

void CANVAS_SHOW::initializeGL()
{
    initializeOpenGLFunctions();
    // Set light warm color background (slightly darker for better grid visibility)
    glClearColor(0.98f, 0.95f, 0.85f, 1.0f);
    
    // Check for OpenGL errors
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        qDebug() << "OpenGL error in initializeGL:" << err;
    }
}

void CANVAS_SHOW::paintGL()
{
    glClear(GL_COLOR_BUFFER_BIT);
    
    // Check for OpenGL errors
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        qDebug() << "OpenGL error after clear:" << err;
    }
    
    // Set up modelview matrix for transformations
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    
    // Apply scaling and offset
    glTranslatef(m_offset.x(), m_offset.y(), 0.0f);
    glScalef(m_scale, m_scale, 1.0f);
    
    // Check for OpenGL errors
    err = glGetError();
    if (err != GL_NO_ERROR) {
        qDebug() << "OpenGL error after matrix setup:" << err;
    }
    
    // Update grid properties and draw
    if (m_grid) {
        qDebug() << "Drawing grid...";
        m_grid->set_scale(m_scale);
        m_grid->set_offset(m_offset);
        m_grid->draw();
        
        // Check for OpenGL errors
        err = glGetError();
        if (err != GL_NO_ERROR) {
            qDebug() << "OpenGL error after grid draw:" << err;
        }
    }
    
    // TODO: Add EDA drawing code here
}

void CANVAS_SHOW::resizeGL(int w, int h)
{
    glViewport(0, 0, w, h);
    
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    
    // Set up orthographic projection with appropriate scale
    float aspect_ratio = static_cast<float>(w) / static_cast<float>(h);
    const float base_size = 1.0f; // 基础大小为1单位
    
    if (aspect_ratio > 1.0f) {
        glOrtho(-aspect_ratio * base_size, aspect_ratio * base_size, -base_size, base_size, -1.0f, 1.0f);
    } else {
        glOrtho(-base_size, base_size, -base_size / aspect_ratio, base_size / aspect_ratio, -1.0f, 1.0f);
    }
}

void CANVAS_SHOW::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton) {
        m_is_panning = true;
        m_last_mouse_pos = event->pos();
        setCursor(Qt::ClosedHandCursor);
    }
}

void CANVAS_SHOW::mouseMoveEvent(QMouseEvent *event)
{
    if (m_is_panning && m_context) {
        QPoint delta = event->pos() - m_last_mouse_pos;
        // 调整平移因子，使鼠标移动和视图平移更加匹配
        m_context->pan(POINT2D(delta.x() * 0.002 / m_scale, -delta.y() * 0.002 / m_scale));
        m_last_mouse_pos = event->pos();
    }
}

void CANVAS_SHOW::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton) {
        m_is_panning = false;
        setCursor(Qt::ArrowCursor);
    }
}

void CANVAS_SHOW::wheelEvent(QWheelEvent *event)
{
    // Zoom in or out based on wheel direction
    if (m_context) {
        if (event->angleDelta().y() > 0) {
            m_context->zoom_in();
        } else {
            m_context->zoom_out();
        }
    }
}

void CANVAS_SHOW::update()
{
    // Set view parameters before updating
    if (m_context) {
        m_context->set_view_parameters_to_canvas();
    }
    
    QOpenGLWidget::update();
}




