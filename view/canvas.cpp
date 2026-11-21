/*
 * canvas.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of Canvas class for EDA drawing area with light warm color background and canvas-related functionality.
 *
 * Last Modified: 2026-02-08
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "canvas.h"
#include "schematic_grid.h"
#include "../schematic/schematic_context.h"
// #include "../schematic/mainwindow.h"
#include "renderer.h"
#include "../schematic/tool_manager.h"
#include "../schematic/items/line_view_item.h"
#include "../schematic/items/point_view_item.h"
#include "log/log_manager.h"
#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include "selection_manager.h"
#include "units.h"
#include "../schematic/interactions/base_action.h"

// 直线绘制相关的静态变量
static POINT2D g_line_start;
static POINT2D g_line_end;
static bool g_is_drawing_line = false;
static std::shared_ptr<eda::graphics::LINE_VIEW_ITEM> g_line_item;

CANVAS_SHOW::CANVAS_SHOW(QWidget *parent) : QOpenGLWidget(parent)
    , m_scale(1.0)
    , m_offset(POINT2D(0.0, 0.0))
    , m_is_panning(false)
    , m_is_dragging(false)
    , m_context(nullptr)
    , m_grid(new SCHEMATIC_GRID())
{
    setObjectName("canvas");
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus); // Enable keyboard focus to receive key events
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

void CANVAS_SHOW::draw_grid(const MATRIX3D& view_matrix)
{
    // 设置网格的视图矩阵
    m_grid->set_view_matrix(view_matrix);

    // 调用网格的draw方法
    m_grid->draw();
}

void CANVAS_SHOW::initializeGL()
{
    // LOG_INFO("Initializing OpenGL in CANVAS_SHOW");
    initializeOpenGLFunctions();
    // LOG_INFO("OpenGL functions initialized successfully in CANVAS_SHOW");
    // Set modern light gray background for better visual appeal
    glClearColor(0.92f, 0.94f, 0.96f, 1.0f);
    // LOG_INFO("Set OpenGL clear color to light gray");
    
    // Get Context 里的 renderer 并初始化
    if(m_context && m_context->get_renderer()) {
        // LOG_INFO("Initializing renderer from context");
        m_context->get_renderer()->initialize();
        // LOG_INFO("Renderer initialized successfully");
    }
    
    // Check for OpenGL errors
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        // LOG_ERROR(QString("OpenGL error in initializeGL: %1").arg(err).toStdString());
    }
}



void CANVAS_SHOW::paintGL()
{
    // LOG_INFO("Starting paintGL in CANVAS_SHOW");
    // 1. 清屏
    glClearColor(0.9f, 0.9f, 0.9f, 1.0f); 
    glClear(GL_COLOR_BUFFER_BIT);
    // LOG_INFO("Cleared OpenGL color buffer with light warm background");
    
    // Check for OpenGL errors
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        // LOG_ERROR(QString("OpenGL error after clear: %1").arg(err).toStdString());
    } else {
        // LOG_INFO("No OpenGL errors after clear");
    }
    
    
    // 3. 核心：让 Context 调用逻辑绘制
    if(m_context) {
        // LOG_INFO("Schematic context is valid, calling render_all()");
        m_context->render_all();
        // LOG_INFO("render_all() completed");

    } else {
        // LOG_INFO("Schematic context is null");
    }
    
    // Check for OpenGL errors
    err = glGetError();
    if (err != GL_NO_ERROR) {
        // LOG_ERROR(QString("OpenGL error after drawing: %1").arg(err).toStdString());
    } else {
        // LOG_INFO("No OpenGL errors after drawing");
    }
    // LOG_INFO("Finished paintGL in CANVAS_SHOW");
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
        return;
    }

    if (m_context) {
        BASE_ACTION* current_action = TOOL_MANAGER::instance()->get_current_action();
        if (current_action) {
            current_action->onMousePress(event, m_context);
        }
    }

    return;
}

void CANVAS_SHOW::mouseMoveEvent(QMouseEvent *event)
{
    if (m_is_panning && m_context) {
        QPoint delta = event->pos() - m_last_mouse_pos;
        // 调整平移因子，使鼠标移动和视图平移更加匹配
        // 使用固定的平移因子，确保在不同缩放级别下平移速度一致
        m_context->pan(POINT2D(delta.x() * mouse_move_sensitivity, -delta.y() * mouse_move_sensitivity));
        m_last_mouse_pos = event->pos();
    }

    

    if (m_context) 
    {
        BASE_ACTION* current_action = TOOL_MANAGER::instance()->get_current_action();
        if (current_action) {
            current_action->onMouseMove(event, m_context);
        }
    }

    // 更新状态栏中的坐标信息
    if (m_context) {
        // 将屏幕坐标转换为世界坐标
        POINT2D screen_pos(event->pos().x(), height() - event->pos().y());
        POINT2D world_pos = m_context->screen_to_world(screen_pos);
        
        m_context->update_coordinates(world_pos);
    }

    return;
}

void CANVAS_SHOW::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton) {
        m_is_panning = false;
        setCursor(Qt::ArrowCursor);
    }

    if (m_context) 
    {
        BASE_ACTION* current_action = TOOL_MANAGER::instance()->get_current_action();
        if (current_action) {
            current_action->onMouseRelease(event, m_context);
        }
    }
    return;

}

void CANVAS_SHOW::wheelEvent(QWheelEvent *event)
{
    // Zoom in or out based on wheel direction
    POINT2D pos(event->position().x(), height() - event->position().y());
    if (m_context) {
        if (event->angleDelta().y() > 0) {
            
            m_context->zoom_in(pos);
        } else {
            m_context->zoom_out(pos);
        }

        POINT2D world_pos = m_context->screen_to_world(pos);
        m_context->update_coordinates(world_pos);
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

void CANVAS_SHOW::keyPressEvent(QKeyEvent *event)
{
    if (!m_context) return;

    if (m_context) 
    {
        BASE_ACTION* current_action = TOOL_MANAGER::instance()->get_current_action();
        if (current_action) {
            current_action->onKeyPress(event, m_context);
        }
    }
    return;
}




