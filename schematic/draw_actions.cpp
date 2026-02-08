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
