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
#include "./items/point_view_item.h"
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
    , m_action_draw_point(nullptr)
    , m_is_drawing_point(false)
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
    delete m_action_draw_point;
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
    
    // Create draw point action
    m_action_draw_point = new QAction(tr("Point"), this);
    m_action_draw_point->setObjectName("actionDrawPoint");
    m_action_draw_point->setToolTip(tr("Draw a point"));
    m_action_draw_point->setIcon(QIcon(":/icon/point.svg"));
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

QAction* DRAW_ACTIONS::get_action_draw_point() const
{
    return m_action_draw_point;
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

    if( m_action_draw_point )
    {
        connect(m_action_draw_point, &QAction::triggered, this, &DRAW_ACTIONS::on_action_draw_point_triggered);
    }
}

void DRAW_ACTIONS::on_action_draw_line_triggered()
{
    LOG_INFO("Draw line action triggered");
    
    if (m_context) {
        LOG_INFO("m_context is valid");
        RENDERER* renderer = m_context->get_renderer();
        if (renderer) {
            LOG_INFO("Renderer is valid, adding line");
    
            auto line = std::make_shared<eda::graphics::LINE_VIEW_ITEM>();
            
            // Define line points in physical units (mm) and convert to internal units
            POINT2D start(Units::mm_to_internal(30.0), Units::mm_to_internal(40.0));
            POINT2D end(Units::mm_to_internal(60.0), Units::mm_to_internal(70.0));
            
            // Set line endpoints
            line->setLineEndpoints(start, end);
            
            // Set line properties
            line->setLineWidth(2.0);
            line->setStrokeColor(0xFF0000FF); // Red color with full opacity
            
            m_context->insert_items_to_scene(line);
            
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

void DRAW_ACTIONS::on_action_draw_point_triggered()
{
    LOG_INFO("Draw point action triggered");
    
    // Toggle point drawing mode
    m_is_drawing_point = !m_is_drawing_point;
    
    if (m_is_drawing_point) {
        LOG_INFO("Entering point drawing mode");
        // TODO: Set cursor to crosshair or other appropriate cursor
    } else {
        LOG_INFO("Exiting point drawing mode");
    }
}