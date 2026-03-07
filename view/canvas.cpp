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
#include "../include/items/point_view_item.h"
#include "../include/items/line_view_item.h"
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
        LOG_ERROR(QString("OpenGL error after clear: %1").arg(err).toStdString());
    } else {
        // LOG_INFO("No OpenGL errors after clear");
    }
    
    
    // 3. 核心：让 Context 调用逻辑绘制
    if(m_context) {
        // LOG_INFO("Schematic context is valid, calling render_all()");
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
        return;
    }

    if (m_context) {
        BASE_ACTION* current_action = TOOL_MANAGER::instance()->get_current_action();
        if (current_action) {
            current_action->onMousePress(event, m_context);
        }
    }

    return;
    if (event->button() == Qt::LeftButton) {
        // 检查是否处于点绘制模式
        TOOL_MANAGER* draw_actions = TOOL_MANAGER::instance();
        if (draw_actions && draw_actions->is_drawing_point()) {
            // 点绘制模式：创建点
            POINT2D screen_pos(event->pos().x(), height() - event->pos().y());
            POINT2D world_pos = m_context->screen_to_world(screen_pos);
            
            // 创建点并设置位置
            auto point = std::make_shared<eda::graphics::POINT_VIEW_ITEM>();
            // 将世界坐标（毫米单位）转换为内部单位（1nm）
            POINT2D internal_pos(Units::mm_to_internal(world_pos.x()), Units::mm_to_internal(world_pos.y()));
            point->setPosition(internal_pos);
            
            // 设置点样式
            eda::graphics::POINT_STYLE_DATA point_style;
            point_style.color = COLOR4D(0.3, 0.8, 0.2, 1.0); // Red color with full opacity
            point_style.size = 2.0;
            point_style.style = eda::graphics::POINT_STYLE::Circle;
            point->setPointStyle(point_style);
            
            // 添加到场景
            m_context->insert_items_to_scene(point);
            m_context->update_canvas();
        }
        // 检查是否处于直线绘制模式
        else if (draw_actions && draw_actions->is_drawing_line()) {
            // 直线绘制模式：确定起点
            POINT2D screen_pos(event->pos().x(), height() - event->pos().y());
            POINT2D world_pos = m_context->screen_to_world(screen_pos);
            POINT2D internal_pos(Units::mm_to_internal(world_pos.x()), Units::mm_to_internal(world_pos.y()));
            
            // 设置起点
            g_line_start = internal_pos;
            g_line_end = internal_pos;
            g_is_drawing_line = true;
            
            // 创建直线对象并添加到场景中
            g_line_item = std::make_shared<eda::graphics::LINE_VIEW_ITEM>();
            g_line_item->setLineEndpoints(g_line_start, g_line_end);
            g_line_item->setLineWidth(2.0);
            g_line_item->setStrokeColor(0xFF0000FF); // Red color with full opacity
            
            // 添加到场景
            m_context->insert_items_to_scene(g_line_item);
            m_context->update_canvas();
            
            LOG_INFO("Line start point set: " + std::to_string(internal_pos.x()) + ", " + std::to_string(internal_pos.y()));
            LOG_INFO("Line item created and added to scene");
        }
        else {
            // 正常模式：选择或拖动
            POINT2D mouse_pos(event->pos().x(), height() - event->pos().y());
            if (m_context && m_context->get_selection_manager()) 
            {
                // 检查是否有选中的图元
                auto manager = m_context->get_selection_manager();
                auto selected_items = manager->get_select_checked_items(mouse_pos);
                if (!selected_items.empty()) 
                {
                    // 有选中的图元，进入拖动模式
                    m_is_dragging = true;
                    m_last_mouse_pos = event->pos();
                    setCursor(Qt::SizeAllCursor);
                } else {
                    // 没有选中的图元，执行选择操作
                    m_context->get_selection_manager()->handle_mouse_press(mouse_pos, event->button());
                }
            }
        }
    }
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

    // 更新状态栏中的坐标信息
    if (m_context) {
        // 将屏幕坐标转换为世界坐标
        POINT2D screen_pos(event->pos().x(), height() - event->pos().y());
        POINT2D world_pos = m_context->screen_to_world(screen_pos);
        
        m_context->update_coordinates(world_pos);
    }

    if (m_context) 
    {
        BASE_ACTION* current_action = TOOL_MANAGER::instance()->get_current_action();
        if (current_action) {
            current_action->onMouseMove(event, m_context);
        }
    }
    return;
    if (m_is_dragging && m_context) {
        // 拖动模式：移动选中的图元
        QPoint delta = event->pos() - m_last_mouse_pos;
        
        // 计算屏幕坐标的变化
        POINT2D screen_delta(delta.x(), -delta.y());
        
        // 将屏幕坐标转换为世界坐标
        POINT2D world_delta = m_context->screen_to_world(screen_delta) - m_context->screen_to_world(POINT2D(0, 0));
        
        // 将世界坐标转换为内部单位
        POINT2D internal_delta(Units::mm_to_internal(world_delta.x()), Units::mm_to_internal(world_delta.y()));
        
        // 移动所有选中的图元
        auto& selected_items = m_context->get_selection_manager()->get_selected_items();
        for (auto& weak_item : selected_items) {
            if (auto item = weak_item.lock()) {
                // 移动点
                if (auto point_item = std::dynamic_pointer_cast<eda::graphics::POINT_VIEW_ITEM>(item)) {
                    POINT2D new_pos = point_item->getPosition() + internal_delta;
                    point_item->setPosition(new_pos);
                }
                // 移动线段
                else if (auto line_item = std::dynamic_pointer_cast<eda::graphics::LINE_VIEW_ITEM>(item)) {
                    POINT2D start = line_item->getStartPoint() + internal_delta;
                    POINT2D end = line_item->getEndPoint() + internal_delta;
                    line_item->setLineEndpoints(start, end);
                }
            }
        }
        
        m_last_mouse_pos = event->pos();
        m_context->update_canvas();
    }
    else 
    {
        // 检查是否处于直线绘制模式
        if (g_is_drawing_line) {
            // 直线绘制模式：更新预览直线
            POINT2D screen_pos(event->pos().x(), height() - event->pos().y());
            POINT2D world_pos = m_context->screen_to_world(screen_pos);
            g_line_end = POINT2D(Units::mm_to_internal(world_pos.x()), Units::mm_to_internal(world_pos.y()));
            
            // 更新直线对象的终点位置
            if (g_line_item) {
                g_line_item->setLineEndpoints(g_line_start, g_line_end);
            }
            
            m_context->update_canvas(); // 触发重绘以显示预览
        }
        else {
            // 其他情况，传递给选择管理器处理选择框更新
            // POINT2D mouse_pos(event->pos().x(), event->pos().y());
            POINT2D mouse_pos(event->pos().x(), height() - event->pos().y());
            if (m_context) {
                m_context->get_selection_manager()->handle_mouse_move(mouse_pos);
            }
        }
    }
    
    // 更新状态栏中的坐标信息
    if (m_context) {
        // 将屏幕坐标转换为世界坐标
        POINT2D screen_pos(event->pos().x(), height() - event->pos().y());
        POINT2D world_pos = m_context->screen_to_world(screen_pos);
        
        m_context->update_coordinates(world_pos);
    }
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

    if (event->button() == Qt::LeftButton) {
        if (g_is_drawing_line) {
            // 直线绘制模式：确定终点
            // 直线已经在mousePressEvent中创建，这里只需要重置状态
            
            // 重置状态
            g_is_drawing_line = false;
            g_line_item.reset(); // 重置直线对象
            LOG_INFO("Line completed from (" + std::to_string(g_line_start.x()) + ", " + std::to_string(g_line_start.y()) + ") to (" + std::to_string(g_line_end.x()) + ", " + std::to_string(g_line_end.y()) + ")");
        }
        else if (m_is_dragging) {
            // 结束拖动操作
            m_is_dragging = false;
            setCursor(Qt::ArrowCursor);
        } else {
            // 结束选择操作
            // POINT2D mouse_pos(event->pos().x(), event->pos().y());
            POINT2D mouse_pos(event->pos().x(), height() - event->pos().y());
            if (m_context && m_context->get_selection_manager()) 
            {
                m_context->get_selection_manager()->handle_mouse_release(mouse_pos, event->button());
            }
        }
    }

    update();
}

void CANVAS_SHOW::wheelEvent(QWheelEvent *event)
{
    // Zoom in or out based on wheel direction
    POINT2D pos(event->position().x(), event->position().y());
    if (m_context) {
        if (event->angleDelta().y() > 0) {
            
            m_context->zoom_in(pos);
        } else {
            m_context->zoom_out(pos);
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


    // Check if ESC key is pressed
    if (event->key() == Qt::Key_Escape) {
        // Get draw actions
        TOOL_MANAGER* draw_actions = TOOL_MANAGER::instance();
        if (draw_actions) {
            // Cancel point drawing state
            draw_actions->set_drawing_point(false);
            // Cancel line drawing state
            draw_actions->set_drawing_line(false);
            if(g_line_item)
            {
                m_context->get_scene()->remove_item(g_line_item);
            }
            
            // Update canvas
            m_context->update_canvas();
        }
    }

    // Call parent class implementation for other keys
    QOpenGLWidget::keyPressEvent(event);
}




