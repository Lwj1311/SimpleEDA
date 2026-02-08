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

SCHEMATIC_CONTEXT::SCHEMATIC_CONTEXT(QWidget* parent)
    : m_canvas(nullptr)
    , m_view_manager(new VIEW_MANAGER())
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
    if (m_renderer) {
        // Draw all lines
        m_renderer->draw_all_lines();
    }
}
