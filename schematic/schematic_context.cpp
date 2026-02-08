/*
 * schematic_context.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of SCHEMATIC_CONTEXT class for managing Canvas and ViewManager.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "schematic_context.h"
#include "view/canvas.h"
#include "view/view_manager.h"
#include "view/renderer.h"

// Include OpenGL headers for rendering
#ifdef _WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

SCHEMATIC_CONTEXT::SCHEMATIC_CONTEXT(QWidget* parent)
    : m_canvas(nullptr)
    , m_view_manager(new eda::graphics::VIEW_MANAGER())
    , m_renderer(new RENDERER())
{
    if (parent) {
        create_canvas(parent);
    }
}

SCHEMATIC_CONTEXT::~SCHEMATIC_CONTEXT()
{
    delete m_view_manager;
    delete m_renderer;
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
}

void SCHEMATIC_CONTEXT::initialize(CANVAS_SHOW* canvas)
{
    m_canvas = canvas;
    if (canvas) {
        canvas->set_schematic_context(this);
    }
}

void SCHEMATIC_CONTEXT::zoom_in()
{
    if (m_view_manager) {
        m_view_manager->zoom_in();
    }
    
    if (m_canvas) {
        m_canvas->update();
    }
}

void SCHEMATIC_CONTEXT::zoom_out()
{
    if (m_view_manager) {
        m_view_manager->zoom_out();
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

void SCHEMATIC_CONTEXT::update_view(double scale, const POINT2D& offset)
{
    if (m_view_manager) {
        m_view_manager->set_scale(scale);
        m_view_manager->set_offset(offset);
    }
    
    if (m_canvas) {
        m_canvas->update();
    }
}

// 当 UI 触发缩放动作时（例如点击了按钮）
void SCHEMATIC_CONTEXT::perform_zoom_in()
{
    if (m_view_manager) {
        m_view_manager->zoom_in();
    }
    
    if (m_canvas) {
        m_canvas->update(); // 在这里统一触发刷新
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

VIEW_MANAGER* SCHEMATIC_CONTEXT::get_view_manager() const
{
    return m_view_manager;
}

RENDERER* SCHEMATIC_CONTEXT::get_renderer() const
{
    return m_renderer;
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
    if (m_canvas && m_view_manager) {
        m_canvas->set_view_parameters(m_view_manager->get_scale(), m_view_manager->get_offset());
    }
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
        // 保存当前的OpenGL状态
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        
        // 设置点大小和颜色
        glPointSize(2.0f);
        glColor3f(0.4f, 0.4f, 0.4f);
        
        // 禁用光照和纹理，确保点能够正确显示
        glDisable(GL_LIGHTING);
        glDisable(GL_TEXTURE_2D);
        
        // 计算网格大小
        double scale = m_view_manager->get_scale();
        double grid_size = 0.5; // 默认0.5mm
        if (scale > 2.0) {
            grid_size = 0.1; // 放大时0.1mm
        } else if (scale < 0.5) {
            grid_size = 1.0; // 缩小时1.0mm
        }
        
        // 计算可见范围
        double view_size = 100.0; // 100单位的可见范围
        double half_view_size = view_size / 2.0;
        
        // 绘制精细网格点
        glBegin(GL_POINTS);
        for (double x = -half_view_size; x <= half_view_size; x += grid_size) {
            for (double y = -half_view_size; y <= half_view_size; y += grid_size) {
                glVertex2d(x, y);
            }
        }
        glEnd();
        
        // 绘制主网格点
        double major_grid_size = grid_size * 5.0;
        glPointSize(3.0f);
        glColor3f(0.2f, 0.2f, 0.2f);
        
        glBegin(GL_POINTS);
        for (double x = -half_view_size; x <= half_view_size; x += major_grid_size) {
            for (double y = -half_view_size; y <= half_view_size; y += major_grid_size) {
                glVertex2d(x, y);
            }
        }
        glEnd();
        
        // 恢复OpenGL状态
        glPopAttrib();
    }
    
    // 绘制所有线条
    m_renderer->draw_all_lines();
    
    // 如果你有其他图层，也可以在这里调用
    // m_renderer->draw_components();
    
    // 4. 如果是 Qt 环境，可能需要触发 Canvas 的更新
    // m_canvas->update();
}
