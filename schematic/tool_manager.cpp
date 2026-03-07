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

#include "tool_manager.h"
#include "log/log_manager.h"
#include "schematic_context.h"
#include "./items/line_view_item.h"
#include "./items/point_view_item.h"
#include "./view/units.h"
#include "./interactions/base_action.h"
#include "./interactions/line_draw_action.h"
#include "./interactions/point_draw_action.h"
#include "./interactions/select_action.h"
// Initialize the static singleton instance
TOOL_MANAGER* TOOL_MANAGER::s_instance = nullptr;

TOOL_MANAGER::TOOL_MANAGER(QObject* parent) : QObject(parent)
    , m_action_draw_line(nullptr)
    , m_action_draw_circle(nullptr)
    , m_action_draw_arc(nullptr)
    , m_action_draw_polyline(nullptr)
    , m_action_draw_spline(nullptr)
    , m_action_draw_point(nullptr)
    , m_is_drawing_point(false)
    , m_is_drawing_line(false)
    , m_context(nullptr)
{
    init_actions();
}

TOOL_MANAGER::~TOOL_MANAGER()
{
    // Clean up actions
    delete m_action_draw_line;
    delete m_action_draw_circle;
    delete m_action_draw_arc;
    delete m_action_draw_polyline;
    delete m_action_draw_spline;
    delete m_action_draw_point;
}

TOOL_MANAGER* TOOL_MANAGER::instance()
{
    if (s_instance == nullptr) {
        s_instance = new TOOL_MANAGER();
    }
    return s_instance;
}

void TOOL_MANAGER::init_actions()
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

QAction* TOOL_MANAGER::get_action_draw_line() const
{
    return m_action_draw_line;
}

QAction* TOOL_MANAGER::get_action_draw_circle() const
{
    return m_action_draw_circle;
}

QAction* TOOL_MANAGER::get_action_draw_arc() const
{
    return m_action_draw_arc;
}

QAction* TOOL_MANAGER::get_action_draw_polyline() const
{
    return m_action_draw_polyline;
}

QAction* TOOL_MANAGER::get_action_draw_spline() const
{
    return m_action_draw_spline;
}

QAction* TOOL_MANAGER::get_action_draw_point() const
{
    return m_action_draw_point;
}

void TOOL_MANAGER::set_action_connection()
{

    if( m_action_draw_line)
    {
        connect(m_action_draw_line, &QAction::triggered, this, &TOOL_MANAGER::on_action_draw_line_triggered);
    }

    if( m_action_draw_circle )
    {
        connect(m_action_draw_circle, &QAction::triggered, this, &TOOL_MANAGER::on_action_draw_circle_triggered);
    }
    
    if( m_action_draw_arc)
    {
        connect(m_action_draw_arc, &QAction::triggered, this, &TOOL_MANAGER::on_action_draw_arc_triggered);
    }

    if( m_action_draw_polyline)
    {
        connect(m_action_draw_polyline, &QAction::triggered, this, &TOOL_MANAGER::on_action_draw_polyline_triggered);
    }

    if( m_action_draw_spline )
    {
        connect(m_action_draw_spline, &QAction::triggered, this, &TOOL_MANAGER::on_action_draw_spline_triggered);
    }

    if( m_action_draw_point )
    {
        connect(m_action_draw_point, &QAction::triggered, this, &TOOL_MANAGER::on_action_draw_point_triggered);
    }
}

void TOOL_MANAGER::on_action_draw_line_triggered()
{
    LOG_INFO("Draw line action triggered");
    
    // Toggle line drawing mode
    m_is_drawing_line = !m_is_drawing_line;
    
    if (m_is_drawing_line) {
        LOG_INFO("Entering line drawing mode");
        // TODO: Set cursor to crosshair or other appropriate cursor
    } else {
        LOG_INFO("Exiting line drawing mode");
    }
}


void TOOL_MANAGER::on_action_draw_circle_triggered()
{
    LOG_INFO("Draw circle action triggered");
    // TODO: Implement draw circle functionality
}

void TOOL_MANAGER::on_action_draw_arc_triggered()
{
    LOG_INFO("Draw arc action triggered");
    // TODO: Implement draw arc functionality
}

void TOOL_MANAGER::on_action_draw_polyline_triggered()
{
    LOG_INFO("Draw polyline action triggered");
    // TODO: Implement draw polyline functionality
}

void TOOL_MANAGER::on_action_draw_spline_triggered()
{
    LOG_INFO("Draw spline action triggered");
    // TODO: Implement draw spline functionality
}

void TOOL_MANAGER::on_action_draw_point_triggered()
{
    LOG_INFO("Draw point action triggered");
    
    // // Toggle point drawing mode
    // m_is_drawing_point = !m_is_drawing_point;
    
    // if (m_is_drawing_point) {
    //     LOG_INFO("Entering point drawing mode");
    //     // TODO: Set cursor to crosshair or other appropriate cursor
    // } else {
    //     LOG_INFO("Exiting point drawing mode");
    // }
    set_current_action(std::make_unique<POINT_DRAW_ACTION>());
}

void TOOL_MANAGER::set_current_action(std::unique_ptr<BASE_ACTION> next_action) 
{
    if (m_current_action) {
        m_current_action->onDeactivate(m_context);
    }

    m_current_action = std::move(next_action);

    if (m_current_action) {
        m_current_action->onActivate(m_context);
    }
}


void TOOL_MANAGER::clear_current_action()
{
    if (m_current_action) {
        m_current_action->onDeactivate(m_context);
        m_current_action.reset(); // 彻底销毁当前 Action 对象
        LOG_INFO("Current action cleared. Back to idle state.");
    }
}

// 当点击“选择”按钮，或按下 ESC 时触发
void TOOL_MANAGER::on_action_select_triggered() {
    LOG_INFO("Switching to Select Tool");
    
    // 1. 切换逻辑对象
    set_current_action(std::make_unique<SELECT_ACTION>());
    
    // 2. UI 状态同步：取消其他所有绘图按钮的选中状态
    // if (m_action_draw_point) m_action_draw_point->setChecked(false);
    // if (m_action_draw_line) m_action_draw_line->setChecked(false);
    // ... 其他按钮 ...
}