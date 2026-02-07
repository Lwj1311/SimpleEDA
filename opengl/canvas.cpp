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
#include "grid.h"
#include <QMouseEvent>
#include <QWheelEvent>

Canvas::Canvas(QWidget *parent) : QOpenGLWidget(parent)
    , m_scale(1.0)
    , m_offset(POINT2D(0.0, 0.0))
    , m_is_panning(false)
    , m_grid(new Grid())
{
    setObjectName("canvas");
    setMouseTracking(true);
}

Canvas::~Canvas()
{
    delete m_grid;
}

void Canvas::initializeGL()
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

void Canvas::paintGL()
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
    glScalef(m_scale, m_scale, 1.0f);
    glTranslatef(m_offset.x(), m_offset.y(), 0.0f);
    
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

void Canvas::resizeGL(int w, int h)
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

void Canvas::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton) {
        m_is_panning = true;
        m_last_mouse_pos = event->pos();
        setCursor(Qt::ClosedHandCursor);
    }
}

void Canvas::mouseMoveEvent(QMouseEvent *event)
{
    if (m_is_panning) {
        QPoint delta = event->pos() - m_last_mouse_pos;
        // 调整平移因子，使鼠标移动和视图平移更加匹配
        pan(POINT2D(delta.x() * 0.002 / m_scale, -delta.y() * 0.002 / m_scale));
        m_last_mouse_pos = event->pos();
    }
}

void Canvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton) {
        m_is_panning = false;
        setCursor(Qt::ArrowCursor);
    }
}

void Canvas::wheelEvent(QWheelEvent *event)
{
    // Zoom in or out based on wheel direction
    if (event->angleDelta().y() > 0) {
        zoom_in();
    } else {
        zoom_out();
    }
}

void Canvas::zoom_in()
{
    double old_scale = m_scale;
    m_scale *= 1.2;
    update();
}

void Canvas::zoom_out()
{
    if (m_scale > 0.1) {
        m_scale /= 1.2;
        update();
    }
}

void Canvas::reset_view()
{
    m_scale = 1.0;
    m_offset = POINT2D(0.0, 0.0);
    update();
}

void Canvas::pan(const POINT2D& delta)
{
    m_offset += delta;
    update();
}

double Canvas::get_scale() const
{
    return m_scale;
}

POINT2D Canvas::get_offset() const
{
    return m_offset;
}




