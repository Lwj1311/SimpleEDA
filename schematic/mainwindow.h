#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "editor_controller.h"
#include "tool_manager.h"
#include <QList>
#include <QMainWindow>

namespace ads {
class CDockManager;
class CDockWidget;
} // namespace ads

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

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override = default;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void init_ui();
    void create_dock_panels();
    void create_menus();
    void create_tool_bars();

    // 创建并连接变换/平移/剪贴板/对齐/层级动作，统一挂到编辑菜单。
    void create_edit_actions(class QMenu* edit_menu);
    void populate_view_menu(class QMenu* view_menu);

    bool confirm_discard_changes();
    bool save_as();
    void update_window_title();
    // 根据当前选择启用/禁用旋转、镜像与平移动作。
    void update_modify_actions();
    // ERC/DRC 结果定位：选中相关对象并把画布中心移到其包围盒。
    void activate_objects(const QList<qulonglong>& ids);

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
    ads::CDockManager* m_dock_manager = nullptr;
    ads::CDockWidget* m_canvas_dock = nullptr;
    ads::CDockWidget* m_property_dock = nullptr;
    ads::CDockWidget* m_filter_dock = nullptr;
    ads::CDockWidget* m_viewport_dock = nullptr;
    ads::CDockWidget* m_library_dock = nullptr;
    ads::CDockWidget* m_netlist_dock = nullptr;
    CANVAS_SHOW* m_canvas = nullptr;
    SELECTION_FILTER_PANEL* m_selection_filter_panel = nullptr;
    GENERAL_PROPERTY_PANEL* m_general_property_panel = nullptr;
    VIEWPORT_PROPERTY_PANEL* m_view_port_panel = nullptr;
    COMPONENT_LIBRARY_PANEL* m_component_library_panel = nullptr;
    NETLIST_PANEL* m_netlist_panel = nullptr;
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
