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
#include <QDockWidget>
#include "mainwindow.h"
#include "SARibbonBar.h"
#include "SARibbonCategory.h"
#include "SARibbonPanel.h"
#include "actions/actions_manager.h"
#include "log/log_manager.h"
#include "schematic_context.h"
#include "tool_manager.h"
#include "view/canvas.h"
#include "view/renderer.h"
#include "view/units.h"
#include "include/core/core_basic_types.h"
// #include "include/items/line_view_item.h"
#include "SARibbonStackedWidget.h"
#include "SARibbonApplicationButton.h"
#include "dialogs/select_filter_panel.h"
#include "dialogs/general_property_panel.h"
#include "dialogs/viewport_property_panel.h"
#include <QGraphicsView>
// #include "status_bar_manager.h"

MainWindow::MainWindow(QWidget* parent)
    : SARibbonMainWindow(parent)
    , m_context(new SCHEMATIC_CONTEXT(this))
    // , m_ptr_test_line(nullptr)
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

    //属性窗口
    create_general_property_panel();
    m_context->set_prop_panel(m_general_property_panel);

    //过滤器窗口
    create_selection_filter_panel();

    //视图属性窗口
    create_viewport_panel();
    
    m_context->set_viewport_panel(m_view_port_panel);

    showMaximized();  // 最大化主窗口

    //更新视图属性
    // m_context->update_viewport_panel_message();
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
    TOOL_MANAGER* tool_manager = TOOL_MANAGER::instance();
    //提供上下文
    tool_manager->set_schematic_context(m_context);
    LOG_INFO("tool_manager instance created");

    // Draw line action
    QAction* action_draw_line = tool_manager->get_action_draw_line();
    LOG_INFO("action_draw_line obtained");
    if (action_draw_line) {
        // connect(action_draw_line, &QAction::triggered, this, &MainWindow::on_action_draw_line_triggered);
        LOG_INFO("Connected action_draw_line to on_action_draw_line_triggered");
        panel->addLargeAction(action_draw_line);
    }

    // Draw circle action
    QAction* action_draw_circle = tool_manager->get_action_draw_circle();
    // connect(action_draw_circle, &QAction::triggered, this, &MainWindow::on_action_draw_circle_triggered);
    panel->addLargeAction(action_draw_circle);

    // Draw arc action
    QAction* action_draw_arc = tool_manager->get_action_draw_arc();
    // connect(action_draw_arc, &QAction::triggered, this, &MainWindow::on_action_draw_arc_triggered);
    panel->addLargeAction(action_draw_arc);

    // Draw polyline action
    QAction* action_draw_polyline = tool_manager->get_action_draw_polyline();
    // connect(action_draw_polyline, &QAction::triggered, this, &MainWindow::on_action_draw_polyline_triggered);
    panel->addLargeAction(action_draw_polyline);

    // Draw spline action
    QAction* action_draw_spline = tool_manager->get_action_draw_spline();
    //connect(action_draw_spline, &QAction::triggered, this, &MainWindow::on_action_draw_spline_triggered);
    panel->addLargeAction(action_draw_spline);
    
    // Draw point action
    QAction* action_draw_point = tool_manager->get_action_draw_point();
    //connect(action_draw_point, &QAction::triggered, this, &MainWindow::on_action_draw_point_triggered);
    panel->addLargeAction(action_draw_point);

    //设置响应函数
    tool_manager->set_action_connection();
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

void MainWindow::create_selection_filter_panel() 
{
    // 1. 创建 DockWidget 容器，设置标题为 "选择筛选器"
    QDockWidget *filterDock = new QDockWidget(tr("选择筛选器"), this);
    
    // 2. 设置 ObjectName（这对保存布局 saveState/restoreState 非常重要）
    filterDock->setObjectName("SelectionFilterDock");

    // 3. 实例化你的自定义筛选器控件
    // 注意：这里将 filterDock 作为父对象，方便内存管理
    m_selection_filter_panel = new SELECTION_FILTER_PANEL(filterDock);

    // 4. 将控件放入 Dock 中
    filterDock->setWidget(m_selection_filter_panel);

    // 5. 设置停靠特性
    // DockWidgetMovable: 可移动, DockWidgetFloatable: 可浮动, DockWidgetClosable: 可关闭
    filterDock->setFeatures(QDockWidget::DockWidgetMovable | 
                            QDockWidget::DockWidgetFloatable | 
                            QDockWidget::DockWidgetClosable);

    // 6. 限制允许停靠的区域（可选，通常 CAD 软件放在左右）
    filterDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    // 7. 将 Dock 添加到主窗口的初始位置（例如右侧）
    addDockWidget(Qt::RightDockWidgetArea, filterDock);

    // connect(m_selection_filter_panel, &SELECTION_FILTER_PANEL::filter_changed, 
    //         this, &MainWindow::onSelectionFilterChanged);

    connect(m_selection_filter_panel, &SELECTION_FILTER_PANEL::filter_changed, 
        this, [this](const SELECTION_MASK& mask){
            // 核心：更新上下文中的状态
            m_context->set_selection_mask(mask);
            
        });
    
    // 8. (可选) 如果你希望默认是显示的
    filterDock->show();
}

void MainWindow::create_viewport_panel()
{
     // 1. 创建 DockWidget 容器
    QDockWidget *dock = new QDockWidget(tr("视图属性"), this);
    
    // 2. 设置 ObjectName（用于恢复布局）
    dock->setObjectName("ViewPortPanel");

    // 3. 实例化自定义属性面板控件
    // 假设 m_general_property_panel 已经在 MainWindow.h 中声明为成员变量
    m_view_port_panel = new VIEWPORT_PROPERTY_PANEL(dock);

    // 4. 将控件放入 Dock 中
    dock->setWidget(m_view_port_panel);

    // 5. 设置特性：可移动、可浮动、可关闭
    dock->setFeatures(QDockWidget::DockWidgetMovable | 
                            QDockWidget::DockWidgetFloatable | 
                            QDockWidget::DockWidgetClosable);

    // 6. 设置允许停靠的区域（通常属性栏固定在左右侧）
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    // 7. 将 Dock 添加到主窗口
    // 如果已经有 RightDockWidgetArea 的插件，addDockWidget 会默认垂直排列它们
    addDockWidget(Qt::LeftDockWidgetArea, dock);

    // 8. 信号槽连接
    // 假设属性面板修改了某个值，需要通知 Context 或刷新视图
    // connect(m_general_property_panel, &GENERAL_PROPERTY_PANEL::property_changed, 
    //     this, [this](){
    //         // 更新场景或重新渲染
    //         if(m_context) {
    //             m_context->update_viewer(); 
    //         }
    //     });

    // 9. (可选) 与 Selection Filter Panel 堆叠在一起（形成 Tab 标签页）
    // 如果你希望它们共享空间而不是上下排布，可以解开下面这行的注释：
    // tabifyDockWidget(findChild<QDockWidget*>("SelectionFilterDock"), propDock);

    // 10. 显示面板
    dock->show();

    return;
}

void MainWindow::create_general_property_panel()
{
    // 1. 创建 DockWidget 容器
    QDockWidget *propDock = new QDockWidget(tr("常规属性"), this);
    
    // 2. 设置 ObjectName（用于恢复布局）
    propDock->setObjectName("GeneralPropertyDock");

    // 3. 实例化自定义属性面板控件
    // 假设 m_general_property_panel 已经在 MainWindow.h 中声明为成员变量
    m_general_property_panel = new GENERAL_PROPERTY_PANEL(propDock);

    // 4. 将控件放入 Dock 中
    propDock->setWidget(m_general_property_panel);

    // 5. 设置特性：可移动、可浮动、可关闭
    propDock->setFeatures(QDockWidget::DockWidgetMovable | 
                            QDockWidget::DockWidgetFloatable | 
                            QDockWidget::DockWidgetClosable);

    // 6. 设置允许停靠的区域（通常属性栏固定在左右侧）
    propDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    // 7. 将 Dock 添加到主窗口
    // 如果已经有 RightDockWidgetArea 的插件，addDockWidget 会默认垂直排列它们
    addDockWidget(Qt::RightDockWidgetArea, propDock);

    // 8. 信号槽连接
    // 假设属性面板修改了某个值，需要通知 Context 或刷新视图
    // connect(m_general_property_panel, &GENERAL_PROPERTY_PANEL::property_changed, 
    //     this, [this](){
    //         // 更新场景或重新渲染
    //         if(m_context) {
    //             m_context->update_viewer(); 
    //         }
    //     });

    // 9. (可选) 与 Selection Filter Panel 堆叠在一起（形成 Tab 标签页）
    // 如果你希望它们共享空间而不是上下排布，可以解开下面这行的注释：
    // tabifyDockWidget(findChild<QDockWidget*>("SelectionFilterDock"), propDock);

    // 10. 显示面板
    propDock->show();

    return;
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    // 只要窗口大小变了，就自动更新面板，无论是因为最大化还是手动拖拽
    m_context->update_viewport_panel_message();
}