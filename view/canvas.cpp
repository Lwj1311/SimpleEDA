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
#include "renderer.h"
#include "log/log_manager.h"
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

void CANVAS_SHOW::draw_grid()
{
    if (!m_context) return;

    // 更新网格的缩放和偏移
    double scale = m_context->get_scale();
    POINT2D offset = m_context->get_offset();
    m_grid->set_scale(scale);
    m_grid->set_offset(offset);

    // 调用网格的draw方法
    m_grid->draw();
}

void CANVAS_SHOW::initializeGL()
{
    LOG_INFO("Initializing OpenGL in CANVAS_SHOW");
    initializeOpenGLFunctions();
    LOG_INFO("OpenGL functions initialized successfully in CANVAS_SHOW");
    // Set modern light gray background for better visual appeal
    glClearColor(0.92f, 0.94f, 0.96f, 1.0f);
    LOG_INFO("Set OpenGL clear color to light gray");
    
    // Get Context 里的 renderer 并初始化
    if(m_context && m_context->get_renderer()) {
        LOG_INFO("Initializing renderer from context");
        m_context->get_renderer()->initialize();
        LOG_INFO("Renderer initialized successfully");
    }
    
    // Check for OpenGL errors
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        LOG_ERROR(QString("OpenGL error in initializeGL: %1").arg(err).toStdString());
    } else {
        LOG_INFO("No OpenGL errors in initializeGL");
    }
    LOG_INFO("Finished initializing OpenGL in CANVAS_SHOW");
}



void CANVAS_SHOW::paintGL()
{
    LOG_INFO("Starting paintGL in CANVAS_SHOW");
    // 1. 清屏
    glClearColor(0.98f, 0.96f, 0.90f, 1.0f); // 浅暖色背景
    glClear(GL_COLOR_BUFFER_BIT);
    LOG_INFO("Cleared OpenGL color buffer with light warm background");
    
    // Check for OpenGL errors
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        LOG_ERROR(QString("OpenGL error after clear: %1").arg(err).toStdString());
    } else {
        LOG_INFO("No OpenGL errors after clear");
    }
    
    // 2. 绘制网格
    if (m_context) {
        LOG_INFO("Drawing grid in paintGL");
        draw_grid();
        LOG_INFO("Grid drawn successfully");
    }
    
    // 3. 核心：让 Context 调用逻辑绘制
    if(m_context) {
        LOG_INFO("Schematic context is valid, calling render_all()");
        m_context->render_all();
        LOG_INFO("render_all() completed");
    } else {
        LOG_INFO("Schematic context is null");
    }
    
    // Check for OpenGL errors
    err = glGetError();
    if (err != GL_NO_ERROR) {
        LOG_ERROR(QString("OpenGL error after drawing: %1").arg(err).toStdString());
    } else {
        LOG_INFO("No OpenGL errors after drawing");
    }
    LOG_INFO("Finished paintGL in CANVAS_SHOW");
}

void CANVAS_SHOW::resizeGL(int w, int h)
{
    glViewport(0, 0, w, h);
    
    // 通知renderer窗口大小变化
    if (m_context && m_context->get_renderer()) {
        m_context->get_renderer()->set_window_size(w, h);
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
        // 使用固定的平移因子，确保在不同缩放级别下平移速度一致
        m_context->pan(POINT2D(delta.x() * 0.005, -delta.y() * 0.005));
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




