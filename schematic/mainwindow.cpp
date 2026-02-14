/*
 * mainwindow.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of MainWindow class for SimpleEDA application,
 *              responsible for initializing the main user interface.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

 #include <QAction>
#include <QWidget>
#include <QDebug>
#include <QColor>
#include <QMessageBox>
#include <QStatusBar>
#include <QLabel>
#include "mainwindow.h"
#include "SARibbonBar.h"
#include "SARibbonCategory.h"
#include "SARibbonPanel.h"
#include "actions/actions_manager.h"
#include "log/log_manager.h"
#include "schematic_context.h"
#include "draw_actions.h"
#include "view/canvas.h"
#include "view/renderer.h"
#include "view/units.h"
#include "include/core/core_basic_types.h"
#include "include/items/line_view_item.h"
#include "SARibbonStackedWidget.h"
#include "SARibbonApplicationButton.h"
// #include "status_bar_manager.h"

MainWindow::MainWindow(QWidget* parent)
    : SARibbonMainWindow(parent)
    , m_context(new SCHEMATIC_CONTEXT(this))
    , m_ptr_test_line(nullptr)
{
    init_ui();
}

MainWindow::~MainWindow()
{
    delete m_context;
}

void MainWindow::init_ui()
{
    setWindowTitle(tr("SimpleEDA"));

    create_ribbon_tabs();
    
    // Get Canvas from schematic context
    CANVAS_SHOW* canvas = m_context->get_canvas();
    if (canvas) {
        setCentralWidget(canvas);
    }

    //初始化状态栏
    // m_statusBarManager = new STATUS_BAR_MANAGER(this);
    
    showMaximized();  // 最大化主窗口
}

void MainWindow::create_ribbon_tabs()
{
    SARibbonBar* ribbon = ribbonBar();
    if (!ribbon) {
        return;
    }

    // Set ribbon theme
    setRibbonTheme(SARibbonTheme::RibbonThemeOffice2016Blue);

    create_ribbon_applicationButton();
    // Create File tab
    SARibbonCategory* category_file = ribbon->addCategoryPage(tr("&File"));
    category_file->setObjectName("categoryFile");
    create_file_panel(category_file);

    // Create Edit tab
    SARibbonCategory* category_edit = ribbon->addCategoryPage(tr("&Edit"));
    category_edit->setObjectName("categoryEdit");
    create_edit_panel(category_edit);

    // Create View tab
    SARibbonCategory* category_view = ribbon->addCategoryPage(tr("&View"));
    category_view->setObjectName("categoryView");
    create_view_panel(category_view);

    // Create Draw tab
    SARibbonCategory* category_draw = ribbon->addCategoryPage(tr("&Draw"));
    category_draw->setObjectName("categoryDraw");
    create_draw_panel(category_draw);
}

void MainWindow::create_ribbon_applicationButton()
{
    SARibbonBar* ribbon = ribbonBar();
    if (!ribbon) {
        return;
    }
    QAbstractButton* btn = ribbon->applicationButton();
    if (!btn) {
        //! cn: SARibbonBar默认就会创建一个SARibbonApplicationButton，因此，在正常情况下，这个位置不会进入
        //! en: SARibbonBar creates a SARibbonApplicationButton by default. Therefore, under normal circumstances, this location will not enter
        btn = new SARibbonApplicationButton(this);
        ribbon->setApplicationButton(btn);
    }
    btn->setText(("&Home"));
}

void MainWindow::create_file_panel(SARibbonCategory* category)
{
    SARibbonPanel* panel = category->addPanel(tr("File"));
    ACTIONS_MANAGER* action_manager = ACTIONS_MANAGER::instance();

    // New action with large icon
    QAction* action_new = action_manager->get_action_new();
    action_new->setIcon(QIcon(":/icon/new.svg"));
    connect(action_new, &QAction::triggered, this, &MainWindow::on_action_new_triggered);
    panel->addLargeAction(action_new);

    // Open action with large icon
    QAction* action_open = action_manager->get_action_open();
    action_open->setIcon(QIcon(":/icon/open.svg"));
    connect(action_open, &QAction::triggered, this, &MainWindow::on_action_open_triggered);
    panel->addLargeAction(action_open);

    // Save action with large icon
    QAction* action_save = action_manager->get_action_save();
    action_save->setIcon(QIcon(":/icon/save.svg"));
    connect(action_save, &QAction::triggered, this, &MainWindow::on_action_save_triggered);
    panel->addLargeAction(action_save);
    addAction(action_save);  // Add to main window for global shortcut
}

void MainWindow::create_edit_panel(SARibbonCategory* category)
{
    SARibbonPanel* panel = category->addPanel(tr("Edit"));
    ACTIONS_MANAGER* action_manager = ACTIONS_MANAGER::instance();

    // Undo action
    QAction* action_undo = action_manager->get_action_undo();
    action_undo->setIcon(QIcon(":/icon/undo.svg"));
    connect(action_undo, &QAction::triggered, this, &MainWindow::on_action_undo_triggered);
    panel->addLargeAction(action_undo);

    // Redo action
    QAction* action_redo = action_manager->get_action_redo();
    action_redo->setIcon(QIcon(":/icon/redo.svg"));
    connect(action_redo, &QAction::triggered, this, &MainWindow::on_action_redo_triggered);
    panel->addLargeAction(action_redo);
}

void MainWindow::create_view_panel(SARibbonCategory* category)
{
    SARibbonPanel* panel = category->addPanel(tr("View"));
    ACTIONS_MANAGER* action_manager = ACTIONS_MANAGER::instance();

    // Zoom in action
    QAction* action_zoom_in = action_manager->get_action_zoom_in();
    action_zoom_in->setIcon(QIcon(":/icon/zoom_in.svg"));
    connect(action_zoom_in, &QAction::triggered, this, &MainWindow::on_action_zoom_in_triggered);
    panel->addLargeAction(action_zoom_in);

    // Zoom out action
    QAction* action_zoom_out = action_manager->get_action_zoom_out();
    action_zoom_out->setIcon(QIcon(":/icon/zoom_out.svg"));
    connect(action_zoom_out, &QAction::triggered, this, &MainWindow::on_action_zoom_out_triggered);
    panel->addLargeAction(action_zoom_out);

    // Center view action
    QAction* action_center_view = action_manager->get_action_center_view();
    action_center_view->setIcon(QIcon(":/icon/center_view.svg"));
    connect(action_center_view, &QAction::triggered, this, &MainWindow::on_action_center_view_triggered);
    panel->addLargeAction(action_center_view);
}

void MainWindow::create_draw_panel(SARibbonCategory* category)
{
    SARibbonPanel* panel = category->addPanel(tr("Draw"));
    DRAW_ACTIONS* draw_actions = DRAW_ACTIONS::instance();
    draw_actions->set_schematic_context(m_context);
    LOG_INFO("draw_actions instance created");

    // Draw line action
    QAction* action_draw_line = draw_actions->get_action_draw_line();
    LOG_INFO("action_draw_line obtained");
    if (action_draw_line) {
        // connect(action_draw_line, &QAction::triggered, this, &MainWindow::on_action_draw_line_triggered);
        LOG_INFO("Connected action_draw_line to on_action_draw_line_triggered");
        panel->addLargeAction(action_draw_line);
    }

    // Draw circle action
    QAction* action_draw_circle = draw_actions->get_action_draw_circle();
    // connect(action_draw_circle, &QAction::triggered, this, &MainWindow::on_action_draw_circle_triggered);
    panel->addLargeAction(action_draw_circle);

    // Draw arc action
    QAction* action_draw_arc = draw_actions->get_action_draw_arc();
    // connect(action_draw_arc, &QAction::triggered, this, &MainWindow::on_action_draw_arc_triggered);
    panel->addLargeAction(action_draw_arc);

    // Draw polyline action
    QAction* action_draw_polyline = draw_actions->get_action_draw_polyline();
    // connect(action_draw_polyline, &QAction::triggered, this, &MainWindow::on_action_draw_polyline_triggered);
    panel->addLargeAction(action_draw_polyline);

    // Draw spline action
    QAction* action_draw_spline = draw_actions->get_action_draw_spline();
    // connect(action_draw_spline, &QAction::triggered, this, &MainWindow::on_action_draw_spline_triggered);
    panel->addLargeAction(action_draw_spline);

    draw_actions->set_action_connection();
}



// ========== File Panel Slots ==========

void MainWindow::on_action_new_triggered()
{
    LOG_INFO("New file action triggered");
    // TODO: Implement new file functionality
}

void MainWindow::on_action_open_triggered()
{
    LOG_INFO("Open file action triggered");
    // TODO: Implement open file functionality
}

void MainWindow::on_action_save_triggered()
{
    LOG_INFO("Save file action triggered");
    // TODO: Implement save file functionality
}

// ========== Edit Panel Slots ==========

void MainWindow::on_action_undo_triggered()
{
    LOG_INFO("Undo action triggered");
    // TODO: Implement undo functionality
}

void MainWindow::on_action_redo_triggered()
{
    LOG_INFO("Redo action triggered");
    // TODO: Implement redo functionality
}

// ========== View Panel Slots ==========

void MainWindow::on_action_zoom_in_triggered()
{
    LOG_INFO("Zoom in action triggered");
    if (m_context) {
        m_context->zoom_in(POINT2D(0,0));
    }
}

void MainWindow::on_action_zoom_out_triggered()
{
    LOG_INFO("Zoom out action triggered");
    if (m_context) {
        m_context->zoom_out(POINT2D(0, 0));
    }
}

void MainWindow::on_action_center_view_triggered()
{
    LOG_INFO("Center view action triggered");
    if (m_context) {
        m_context->reset_view();
    }
}

// ========== Draw Panel Slots ==========

// void MainWindow::on_action_draw_line_triggered()
// {
//     LOG_INFO("Draw line action triggered");
    
//     // Get renderer from schematic context
//     if (m_context) {
//         LOG_INFO("m_context is valid");
//         RENDERER* renderer = m_context->get_renderer();
//         if (renderer) {
//             LOG_INFO("Renderer is valid, adding line");
            
//             // Test LINE_VIEW_ITEM functionality
//             // Create a LINE_VIEW_ITEM object if it doesn't exist
//             if (!m_ptr_test_line) {
//                 m_ptr_test_line = std::make_shared<eda::graphics::LINE_VIEW_ITEM>();
//             }
            
//             // Define line points in physical units (mm) and convert to internal units
//             // 1mm = 1,000,000 internal units
//             POINT2D start(Units::mm_to_internal(30.0), Units::mm_to_internal(40.0));
//             POINT2D end(Units::mm_to_internal(60.0), Units::mm_to_internal(70.0));
            
//             // Set line endpoints
//             m_ptr_test_line->setLineEndpoints(start, end);
            
//             // Set line properties
//             m_ptr_test_line->setLineWidth(2.0);
//             m_ptr_test_line->setStrokeColor(0xFF0000FF); // Red color with full opacity
            
//             // Use LINE_VIEW_ITEM with scene->insert_item()
//             // This ensures the line is added to the scene and will be drawn in render_all()
//             SCHEMATIC_SCENE* scene = m_context->get_scene();
//             if (scene) {
//                 scene->insert_item(m_ptr_test_line);
//                 LOG_INFO("Line added to scene via LINE_VIEW_ITEM");
//             } else {
//                 LOG_INFO("Scene is null");
//             }
            
//             // Update canvas to show the line
//             CANVAS_SHOW* canvas = m_context->get_canvas();
//             if (canvas) {
//                 canvas->update();
//             }
            
//             LOG_INFO("LINE_VIEW_ITEM test completed");
//         } else {
//             LOG_INFO("Renderer is null");
//         }
//     } else {
//         LOG_INFO("m_context is null");
//     }
// }

// void MainWindow::on_action_draw_circle_triggered()
// {
//     LOG_INFO("Draw circle action triggered");
//     // TODO: Implement draw circle functionality
// }

// void MainWindow::on_action_draw_arc_triggered()
// {
//     LOG_INFO("Draw arc action triggered");
//     // TODO: Implement draw arc functionality
// }

// void MainWindow::on_action_draw_polyline_triggered()
// {
//     LOG_INFO("Draw polyline action triggered");
//     // TODO: Implement draw polyline functionality
// }

// void MainWindow::on_action_draw_spline_triggered()
// {
//     LOG_INFO("Draw spline action triggered");
//     // TODO: Implement draw spline functionality
// }


// ========== Status Bar Methods ==========

// void MainWindow::init_status_bar()
// {
//     // Create status bar
//     QStatusBar* status_bar = statusBar();
//     if (!status_bar) {
//         status_bar = new QStatusBar(this);
//         setStatusBar(status_bar);
//     }
    
//     // Create status message label
//     m_status_message_label = new QLabel(tr("Ready"), this);
//     m_status_message_label->setAlignment(Qt::AlignLeft);
//     m_status_message_label->setMinimumWidth(200);
    
//     // Create coordinates label
//     m_coordinates_label = new QLabel(tr("X: 0.00 mm, Y: 0.00 mm"), this);
//     m_coordinates_label->setAlignment(Qt::AlignRight);
//     m_coordinates_label->setMinimumWidth(200);
    
//     // Add labels to status bar
//     status_bar->addWidget(m_status_message_label, 1);
//     status_bar->addWidget(m_coordinates_label);
// }

// void MainWindow::update_status_bar_message(const QString& message)
// {
//     if (m_status_message_label) {
//         m_status_message_label->setText(message);
//     }
// }

// void MainWindow::update_coordinates(const POINT2D& pos)
// {
//     if (m_coordinates_label) {
//         // Convert internal units to mm
//         // double x_mm = Units::internal_to_mm(pos.x());
//         // double y_mm = Units::internal_to_mm(pos.y());
        
//         // Update coordinates label
//         QString coordinates_text = QString(tr("X: %1 mm, Y: %2 mm")).arg(pos.x(), 0, 'f', 2).arg(pos.y(), 0, 'f', 2);
//         m_coordinates_label->setText(coordinates_text);
//     }
// }

