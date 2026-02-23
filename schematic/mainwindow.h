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
class DRAW_ACTIONS;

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
    
public:
    // Status bar public methods
    void update_coordinates(const POINT2D& pos);
    
    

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
    // Schematic context
    SCHEMATIC_CONTEXT* m_context;

};

#endif