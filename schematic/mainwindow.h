#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "editor_controller.h"
#include "tool_manager.h"
#include "SARibbonMainWindow.h"
#include <QList>

class SARibbonCategory;
class CANVAS_SHOW;
class SELECTION_FILTER_PANEL;
class GENERAL_PROPERTY_PANEL;
class VIEWPORT_PROPERTY_PANEL;
class COMPONENT_LIBRARY_PANEL;
class NETLIST_PANEL;
class STATUS_BAR_MANAGER;
class QAction;
class QCheckBox;
class QCloseEvent;
class QComboBox;
class QDockWidget;

class MainWindow : public SARibbonMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override = default;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void init_ui();
    void create_ribbon_tabs();
    void create_ribbon_application_button();
    void create_file_panel(SARibbonCategory* category);
    void create_edit_panel(SARibbonCategory* category);
    void create_view_panel(SARibbonCategory* category);
    void create_draw_panel(SARibbonCategory* category);
    void create_place_panel(SARibbonCategory* category);
    void create_dock_panels();

    bool confirm_discard_changes();
    bool save_as();
    void update_window_title();
    // 根据当前选择启用/禁用旋转、镜像与平移动作。
    void update_modify_actions();

    void on_action_new_triggered();
    void on_action_open_triggered();
    void on_action_save_triggered();
    void on_action_save_as_triggered();
    void on_action_undo_triggered();
    void on_action_redo_triggered();
    void on_action_zoom_in_triggered();
    void on_action_zoom_out_triggered();
    void on_action_center_view_triggered();

    EditorController m_editor;
    ToolController m_tools;
    CANVAS_SHOW* m_canvas = nullptr;
    SELECTION_FILTER_PANEL* m_selection_filter_panel = nullptr;
    GENERAL_PROPERTY_PANEL* m_general_property_panel = nullptr;
    VIEWPORT_PROPERTY_PANEL* m_view_port_panel = nullptr;
    COMPONENT_LIBRARY_PANEL* m_component_library_panel = nullptr;
    NETLIST_PANEL* m_netlist_panel = nullptr;
    QDockWidget* m_netlist_dock = nullptr;
    QAction* m_netlist_action = nullptr;
    QComboBox* m_grid_size_combo = nullptr;
    QCheckBox* m_grid_visible_check = nullptr;
    QCheckBox* m_snap_enabled_check = nullptr;
    STATUS_BAR_MANAGER* m_status_bar = nullptr;
    QList<QAction*> m_transform_actions;
    QList<QAction*> m_move_actions;
    QList<QAction*> m_clipboard_actions;
    QList<QAction*> m_align_actions;
    QList<QAction*> m_z_order_actions;
    QAction* m_paste_action = nullptr;
};

#endif
