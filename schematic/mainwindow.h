/*
 * mainwindow.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Main window class for SimpleEDA application, providing
 *              the main user interface with ribbon bar functionality.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "SARibbonBar.h"
#include "SARibbonMainWindow.h"
#include "core/core_basic_types.h"

class SCHEMATIC_CONTEXT;
class TOOL_MANAGER;
class SELECTION_FILTER_PANEL;
class SELECTION_MASK;
class GENERAL_PROPERTY_PANEL;
class VIEWPORT_PROPERTY_PANEL;

class MainWindow : public SARibbonMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    void init_ui();
    void create_ribbon_tabs();
    void create_file_panel(SARibbonCategory* category);
    void create_edit_panel(SARibbonCategory* category);
    void create_view_panel(SARibbonCategory* category);
    void create_draw_panel(SARibbonCategory* category);
    void create_ribbon_applicationButton();
    //创建SELECTION_FILTER_PANEL
    void create_selection_filter_panel();
    //创建属性panel
    void create_general_property_panel();

    void create_viewport_panel();

public:
    // Status bar public methods
    // void update_coordinates(const POINT2D& pos);
    
    // void onSelectionFilterChanged(const SELECTION_MASK &mask);

    void resizeEvent(QResizeEvent *event) override;
    

private Q_SLOTS:
    // Slots for File panel actions
    void on_action_new_triggered();
    void on_action_open_triggered();
    void on_action_save_triggered();
    
    // Slots for Edit panel actions
    void on_action_undo_triggered();
    void on_action_redo_triggered();
    
    // Slots for View panel actions
    void on_action_zoom_in_triggered();
    void on_action_zoom_out_triggered();
    void on_action_center_view_triggered();

private:
    SELECTION_FILTER_PANEL* m_selection_filter_panel;
    GENERAL_PROPERTY_PANEL* m_general_property_panel;
    VIEWPORT_PROPERTY_PANEL* m_view_port_panel;



private:
    // Schematic context
    SCHEMATIC_CONTEXT* m_context;

};

#endif