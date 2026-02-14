/*
 * draw_actions.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-08
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of DRAW_ACTIONS class for managing drawing actions
 *              in SimpleEDA application.
 *
 * Last Modified: 2026-02-08
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "draw_actions.h"
#include "log/log_manager.h"
#include "schematic_context.h"
#include "./items/line_view_item.h"
#include "./view/units.h"

// Initialize the static singleton instance
DRAW_ACTIONS* DRAW_ACTIONS::s_instance = nullptr;

DRAW_ACTIONS::DRAW_ACTIONS(QObject* parent)
    : QObject(parent)
    , m_action_draw_line(nullptr)
    , m_action_draw_circle(nullptr)
    , m_action_draw_arc(nullptr)
    , m_action_draw_polyline(nullptr)
    , m_action_draw_spline(nullptr)
{
    init_actions();
}

DRAW_ACTIONS::~DRAW_ACTIONS()
{
    // Clean up actions
    delete m_action_draw_line;
    delete m_action_draw_circle;
    delete m_action_draw_arc;
    delete m_action_draw_polyline;
    delete m_action_draw_spline;
}

DRAW_ACTIONS* DRAW_ACTIONS::instance()
{
    if (s_instance == nullptr) {
        s_instance = new DRAW_ACTIONS();
    }
    return s_instance;
}

void DRAW_ACTIONS::init_actions()
{
    // Create draw line action
    m_action_draw_line = new QAction(tr("Line"), this);
    m_action_draw_line->setObjectName("actionDrawLine");
    m_action_draw_line->setToolTip(tr("Draw a line"));
    m_action_draw_line->setIcon(QIcon(":/icon/line.svg"));

    // Create draw circle action
    m_action_draw_circle = new QAction(tr("Circle"), this);
    m_action_draw_circle->setObjectName("actionDrawCircle");
    m_action_draw_circle->setToolTip(tr("Draw a circle"));
    m_action_draw_circle->setIcon(QIcon(":/icon/circle.svg"));

    // Create draw arc action
    m_action_draw_arc = new QAction(tr("Arc"), this);
    m_action_draw_arc->setObjectName("actionDrawArc");
    m_action_draw_arc->setToolTip(tr("Draw an arc"));
    m_action_draw_arc->setIcon(QIcon(":/icon/arc.svg"));

    // Create draw polyline action
    m_action_draw_polyline = new QAction(tr("Polyline"), this);
    m_action_draw_polyline->setObjectName("actionDrawPolyline");
    m_action_draw_polyline->setToolTip(tr("Draw a polyline"));
    m_action_draw_polyline->setIcon(QIcon(":/icon/polyline.svg"));

    // Create draw spline action
    m_action_draw_spline = new QAction(tr("Spline"), this);
    m_action_draw_spline->setObjectName("actionDrawSpline");
    m_action_draw_spline->setToolTip(tr("Draw a spline"));
    m_action_draw_spline->setIcon(QIcon(":/icon/spline.svg"));
}

QAction* DRAW_ACTIONS::get_action_draw_line() const
{
    return m_action_draw_line;
}

QAction* DRAW_ACTIONS::get_action_draw_circle() const
{
    return m_action_draw_circle;
}

QAction* DRAW_ACTIONS::get_action_draw_arc() const
{
    return m_action_draw_arc;
}

QAction* DRAW_ACTIONS::get_action_draw_polyline() const
{
    return m_action_draw_polyline;
}

QAction* DRAW_ACTIONS::get_action_draw_spline() const
{
    return m_action_draw_spline;
}

void DRAW_ACTIONS::set_action_connection()
{

    if( m_action_draw_line)
    {
        connect(m_action_draw_line, &QAction::triggered, this, &DRAW_ACTIONS::on_action_draw_line_triggered);
    }

    if( m_action_draw_circle )
    {
        connect(m_action_draw_circle, &QAction::triggered, this, &DRAW_ACTIONS::on_action_draw_circle_triggered);
    }
    
    if( m_action_draw_arc)
    {
        connect(m_action_draw_arc, &QAction::triggered, this, &DRAW_ACTIONS::on_action_draw_arc_triggered);
    }

    if( m_action_draw_polyline)
    {
        connect(m_action_draw_polyline, &QAction::triggered, this, &DRAW_ACTIONS::on_action_draw_polyline_triggered);
    }

    if( m_action_draw_spline )
    {
        connect(m_action_draw_spline, &QAction::triggered, this, &DRAW_ACTIONS::on_action_draw_spline_triggered);
    }
}

void DRAW_ACTIONS::on_action_draw_line_triggered()
{
    LOG_INFO("Draw line action triggered");
    
    // Get renderer from schematic context
    if (m_context) {
        LOG_INFO("m_context is valid");
        RENDERER* renderer = m_context->get_renderer();
        if (renderer) {
            LOG_INFO("Renderer is valid, adding line");
            
            // Test LINE_VIEW_ITEM functionality
            // Create a LINE_VIEW_ITEM object if it doesn't exist
            // if (!m_ptr_test_line) {
            //     m_ptr_test_line = std::make_shared<eda::graphics::LINE_VIEW_ITEM>();
            // }
            auto line = std::make_shared<eda::graphics::LINE_VIEW_ITEM>();
            
            // Define line points in physical units (mm) and convert to internal units
            // 1mm = 1,000,000 internal units
            POINT2D start(Units::mm_to_internal(30.0), Units::mm_to_internal(40.0));
            POINT2D end(Units::mm_to_internal(60.0), Units::mm_to_internal(70.0));
            
            // Set line endpoints
            line->setLineEndpoints(start, end);
            
            // Set line properties
            line->setLineWidth(2.0);
            line->setStrokeColor(0xFF0000FF); // Red color with full opacity
            
            // Use LINE_VIEW_ITEM with scene->insert_item()
            // This ensures the line is added to the scene and will be drawn in render_all()
            // SCHEMATIC_SCENE* scene = m_context->get_scene();
            // if (scene) {
            //     scene->insert_item(m_ptr_test_line);
            //     LOG_INFO("Line added to scene via LINE_VIEW_ITEM");
            // } else {
            //     LOG_INFO("Scene is null");
            // }
            m_context->insert_items_to_scene(line);
            
            // Update canvas to show the line
            // CANVAS_SHOW* canvas = m_context->get_canvas();
            // if (canvas) {
            //     canvas->update();
            // }
            m_context->update_canvas();
            LOG_INFO("LINE_VIEW_ITEM test completed");
        } else {
            LOG_INFO("Renderer is null");
        }
    } else {
        LOG_INFO("m_context is null");
    }
}


void DRAW_ACTIONS::on_action_draw_circle_triggered()
{
    LOG_INFO("Draw circle action triggered");
    // TODO: Implement draw circle functionality
}

void DRAW_ACTIONS::on_action_draw_arc_triggered()
{
    LOG_INFO("Draw arc action triggered");
    // TODO: Implement draw arc functionality
}

void DRAW_ACTIONS::on_action_draw_polyline_triggered()
{
    LOG_INFO("Draw polyline action triggered");
    // TODO: Implement draw polyline functionality
}

void DRAW_ACTIONS::on_action_draw_spline_triggered()
{
    LOG_INFO("Draw spline action triggered");
    // TODO: Implement draw spline functionality
}