/*
 * schematic_context.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of SCHEMATIC_CONTEXT class for managing Canvas and ViewManager.
 *
 * Last Modified: 2026-02-08
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "schematic_context.h"
#include "view/canvas.h"
#include "view/view_manager.h"
#include "view/renderer.h"
#include "view/schematic_scene.h"
#include "view/selection_manager.h"
#include "view/units.h"
#include "log/log_manager.h"
#include "status_bar_manager.h"
#include "./items/view_item.h"
#include <QPoint>
// Include OpenGL headers for rendering
#ifdef _WIN32
#include <windows.h>
#endif

#include <GL/gl.h>
#include "../dialogs/viewport_property_panel.h"
#include <viewport_state_data.h>

SCHEMATIC_CONTEXT::SCHEMATIC_CONTEXT(QWidget* parent)
    : m_parent(parent)
    , m_canvas(nullptr)
    , m_view_manager(new eda::graphics::VIEW_MANAGER())
    , m_renderer(new RENDERER())
    , m_scene(new eda::core::SCHEMATIC_SCENE())
    , m_selection_manager(new SELECTION_MANAGER())
    , m_status_bar_manager( new STATUS_BAR_MANAGER(parent))
{
    if (parent) {
        create_canvas(parent);
    }
}

SCHEMATIC_CONTEXT::~SCHEMATIC_CONTEXT()
{
    delete m_view_manager;
    delete m_renderer;
    delete m_scene;
    delete m_selection_manager;
    // Don't delete m_canvas here because it's parented to the main window
}

// Create and initialize canvas
void SCHEMATIC_CONTEXT::create_canvas(QWidget* parent)
{
    // Create canvas
    CANVAS_SHOW* canvas = new CANVAS_SHOW(parent);
    
    // Initialize canvas with this context
    m_canvas = canvas;
    canvas->set_schematic_context(this);
    
    // Set canvas and context for selection manager
    // m_selection_manager->set_canvas(canvas);
    m_selection_manager->set_context(this);
}


void SCHEMATIC_CONTEXT::zoom_in(const POINT2D& screen_pos)
{
    if (m_view_manager) {
        m_view_manager->zoom_in(screen_pos);
    }
    
    if (m_canvas) {
        m_canvas->update();
    }
}

void SCHEMATIC_CONTEXT::zoom_out(const POINT2D& screen_pos)
{
    if (m_view_manager) {
        m_view_manager->zoom_out(screen_pos);
    }
    
    if (m_canvas) {
        m_canvas->update();
    }
}

void SCHEMATIC_CONTEXT::reset_view()
{
    if (m_view_manager) {
        m_view_manager->reset_view();
    }
    
    if (m_canvas) {
        m_canvas->update();
    }
}

void SCHEMATIC_CONTEXT::pan(const POINT2D& delta)
{
    if (m_view_manager) {
        m_view_manager->pan(delta);
    }
    
    if (m_canvas) {
        m_canvas->update();
    }
}

void SCHEMATIC_CONTEXT::update_viewport_panel_message()
{
    if( m_view_port_panel )
    {
        VIEWPORT_STATE_DATA  view_port_state{};
        view_port_state.canvasSize = POINT2D( m_canvas->width(), m_canvas->height());
        view_port_state.scaleFactor = m_view_manager->get_scale();
        view_port_state.translateVec = m_view_manager->get_offset();
        view_port_state.viewMatrix = m_view_manager->get_view_matrix();
        view_port_state.viewPort =  get_current_viewport_world();
        view_port_state.centerPoint = view_port_state.viewPort.center();
        m_view_port_panel->setData(view_port_state);
    }
}

void SCHEMATIC_CONTEXT::update_canvas()
{
    if( m_canvas )
    {
        m_canvas->update();
    }
}


void SCHEMATIC_CONTEXT::insert_items_to_scene(std::shared_ptr<eda::graphics::VIEW_ITEM> item)
{
    if( m_scene)
    {
        m_scene->insert_item(item);
    }
}
// 当 Canvas 发生鼠标拖拽时，通知 Manager 计算，然后刷新
void SCHEMATIC_CONTEXT::on_canvas_panned(const POINT2D& delta)
{
    if (m_view_manager) {
        m_view_manager->pan(delta);
    }
    
    if (m_canvas) {
        m_canvas->update();
    }
}

CANVAS_SHOW* SCHEMATIC_CONTEXT::get_canvas() const
{
    return m_canvas;
}

int SCHEMATIC_CONTEXT::get_canvas_height()
{
    return m_canvas->height();
}

VIEW_MANAGER* SCHEMATIC_CONTEXT::get_view_manager() const
{
    return m_view_manager;
}

RENDERER* SCHEMATIC_CONTEXT::get_renderer() const
{
    return m_renderer;
}

// Get scene
SCHEMATIC_SCENE* SCHEMATIC_CONTEXT::get_scene() const
{
    return m_scene;
}

// Get selection manager
SELECTION_MANAGER* SCHEMATIC_CONTEXT::get_selection_manager() const
{
    return m_selection_manager;
}

// Get current viewport in world coordinates
RECT_BOX SCHEMATIC_CONTEXT::get_current_viewport_world() const
{
    if (!m_canvas || !m_view_manager) {
        return RECT_BOX(); // 返回空
    }

    // 1. 获取屏幕的两个对角点 (屏幕空间坐标)
    POINT2D screen_min(0, 0);
    POINT2D screen_max(m_canvas->width(), m_canvas->height());

    // 2. 转换为世界坐标
    POINT2D world_min = m_view_manager->screen_to_world(screen_min);
    POINT2D world_max = m_view_manager->screen_to_world(screen_max);

    // // 3. 将世界坐标转换为内部单位
    // // 注意：这里假设世界坐标的单位是毫米
    POINT2D internal_min(Units::mm_to_internal(world_min.x()), Units::mm_to_internal(world_min.y()));
    POINT2D internal_max(Units::mm_to_internal(world_max.x()), Units::mm_to_internal(world_max.y()));



    // 4. 构造 RECT_BOX
    RECT_BOX viewport;
    viewport.extend(internal_min);
    viewport.extend(internal_max);

    return viewport;
}

// Get view parameters
double SCHEMATIC_CONTEXT::get_scale() const
{
    if (m_view_manager) {
        return m_view_manager->get_scale();
    }
    return 1.0;
}

POINT2D SCHEMATIC_CONTEXT::get_offset() const
{
    if (m_view_manager) {
        return m_view_manager->get_offset();
    }
    return POINT2D(0.0, 0.0);
}

// Set view parameters to canvas
void SCHEMATIC_CONTEXT::set_view_parameters_to_canvas()
{
    if (m_canvas && m_view_manager) 
    {
        m_canvas->set_view_parameters(m_view_manager->get_scale(), m_view_manager->get_offset());
    }
    update_viewport_panel_message();
}

// Render all elements
void SCHEMATIC_CONTEXT::render_all()
{
    if (!m_view_manager || !m_renderer || !m_canvas) return;

    // 1. 从 View Manager 获取最新的变换矩阵 (Eigen Matrix3d)
    MATRIX3D view_matrix = m_view_manager->get_view_matrix();

    // 2. 将矩阵交给 Renderer，准备开始这一帧的渲染
    // 我们在 Renderer 内部会将这个 Matrix3d 应用到 OpenGL 的 ModelView 栈
    m_renderer->begin_frame(view_matrix);

    // 3. 执行具体的绘制任务
    // 绘制网格
    if (m_canvas) {
        m_canvas->draw_grid(view_matrix);
    }
    
    // 绘制场景中的所有可见图元
    // 使用SCHEMATIC_SCENE对象管理图元
    // 获取当前视口（世界坐标）
    RECT_BOX viewport = get_current_viewport_world();
    m_renderer->render_scene(m_scene, viewport);
}

// Coordinate conversion: screen to world
POINT2D SCHEMATIC_CONTEXT::screen_to_world(const POINT2D& screen_pos) const
{
    if (m_view_manager) {
        return m_view_manager->screen_to_world(screen_pos);
    }
    return screen_pos;
}

POINT2D SCHEMATIC_CONTEXT::get_internal_pos_from_screen_pos(const QPoint& screen_pos, bool y_reversed)
{
    POINT2D world_pos;
    if( y_reversed == false)
    {
        world_pos = screen_to_world(POINT2D(screen_pos.x(), screen_pos.y()));
    }else
    {
        POINT2D screen_pos_revesed(screen_pos.x(), get_canvas_height() - screen_pos.y());
        world_pos = screen_to_world(screen_pos_revesed);
    }
    return POINT2D(Units::mm_to_internal(world_pos.x()), Units::mm_to_internal(world_pos.y()));
}

// Get parent widget
QWidget* SCHEMATIC_CONTEXT::parent() const
{
    return m_parent;
}

void SCHEMATIC_CONTEXT::update_status_message(const QString& message)
{
    if( m_status_bar_manager)
    {
        m_status_bar_manager->update_status_message(message);
    }
}


void SCHEMATIC_CONTEXT::update_coordinates(const POINT2D& pos)
{
    if( m_status_bar_manager)
    {
        m_status_bar_manager->update_coordinates(pos);
    }
}