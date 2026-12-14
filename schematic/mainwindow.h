#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "core/project.h"
#include "core/page.h"
#include "tool_manager.h"

#include "core/hierarchical_bom.h"
#include "core/hierarchical_erc.h"
#include "core/hierarchical_netlist.h"
#include "dialogs/hierarchy_tree_panel.h"
#include <QList>
#include <QMainWindow>
#include <cstdint>
#include <optional>
#include <vector>

namespace ads {
class CDockManager;
class CDockWidget;
} // namespace ads

class CANVAS_SHOW;
class DOCUMENT_CONTEXT;
class DOCUMENT_MANAGER;
class PANEL_TOGGLE_BALL;
class PROJECT_TREE_PANEL;
class HIERARCHY_TREE_PANEL;
class SELECTION_FILTER_PANEL;
class GENERAL_PROPERTY_PANEL;
class VIEWPORT_PROPERTY_PANEL;
class COMPONENT_LIBRARY_PANEL;
class NETLIST_PANEL;
class STATUS_BAR_MANAGER;
class SYMBOL_EDITOR_WINDOW;
class EditorController;
class QAction;
class QActionGroup;
class QCheckBox;
class QCloseEvent;
class QComboBox;
class QEvent;
class QStackedWidget;
class QTabWidget;
class QWidget;
enum class PROJECT_TREE_COMMAND;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;
    // 跟随文档区尺寸变化重排左右悬浮球。
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void init_ui();
    void create_dock_panels();
    void create_menus();
    void create_tool_bars();

    // 创建并连接变换/平移/剪贴板/对齐/层级动作，统一挂到编辑菜单。
    void create_edit_actions(class QMenu* edit_menu);
    void populate_view_menu(class QMenu* view_menu);
    // 中央文档标签页与多文档管理器。
    void create_document_area();
    // 创建画布左右边缘的面板显隐悬浮球。
    void create_panel_toggle_balls();
    void position_panel_toggle_balls();
    // 登记某一侧的停靠面板，并跟随其显隐刷新悬浮球状态。
    void register_panel_dock(bool left_side, ads::CDockWidget* dock);
    // 收起/展开某一侧的整组停靠面板。
    void toggle_panel_side(bool left_side);
    void update_panel_toggle_state(bool left_side);
    // 没有打开文档时显示空白占位页，否则显示文档标签页。
    void update_document_placeholder();

    // 活动文档访问器：没有打开文档时返回 nullptr。
    [[nodiscard]] EditorController* active_editor() const;
    [[nodiscard]] DOCUMENT_CONTEXT* active_context() const;
    [[nodiscard]] CANVAS_SHOW* active_canvas() const;

    // 文档生命周期回调。
    void on_context_opened(DOCUMENT_CONTEXT* context);
    void on_context_activated(DOCUMENT_CONTEXT* context);
    void on_context_closed(DOCUMENT_CONTEXT* context);
    void on_context_dirty_changed(DOCUMENT_CONTEXT* context);
    void on_context_saved(DOCUMENT_CONTEXT* context);
    void activate_context(DOCUMENT_CONTEXT* context);

    void update_window_title();
    // 根据当前选择启用/禁用旋转、镜像与平移动作。
    void update_modify_actions();
    // 同步图纸幅面菜单的勾选与可用状态。
    void update_page_actions();
    // 切换活动图纸的幅面并适配视图。
    void apply_page_size(eda::core::PageSize size);
    void refresh_undo_redo_actions();
    // 把上下文的打开/脏状态同步到项目树。
    void sync_tree_state(DOCUMENT_CONTEXT* context);
    void sync_all_tree_states();
    // 展示打开时的位号一致性告警（一次），随后清空避免重复弹窗。
    void report_open_warnings(DOCUMENT_CONTEXT* context);

    // 项目生命周期。
    void start_untitled_project();
    void new_project();
    void open_project();
    bool save_project();
    bool save_project_as();
    bool close_project();
    bool ensure_project_saved();
    void mark_project_dirty();
    void on_project_command(PROJECT_TREE_COMMAND command, std::uint64_t node_id);

    // 项目树命令实现。
    void open_sheet_node(std::uint64_t node_id);
    void open_external_schematic(const QString& path);
    void new_schematic(std::uint64_t parent_id);
    void new_folder(std::uint64_t parent_id);
    void rename_node(std::uint64_t node_id);
    void remove_from_project(std::uint64_t node_id, bool delete_file);
    void reveal_node(std::uint64_t node_id);
    void copy_node_path(std::uint64_t node_id);
    void relocate_sheet(std::uint64_t node_id);
    void create_blank_sheet(std::uint64_t node_id);
    void show_project_properties();
    // 层次图：放置图纸符号、双击下钻与返回上层。
    void place_sheet_symbol();
    void go_back_to_parent_sheet();
    void open_child_sheet(std::uint64_t sheet_id);
    // 层次图：入口同步与层次校验。
    void sync_sheet_symbol_entries();
    void validate_hierarchy();
    // 项目层次网表：以未被引用的图纸为顶层递归展开。
    [[nodiscard]] eda::core::HierarchicalNetlist build_hierarchical_netlist();
    [[nodiscard]] std::vector<eda::core::HIER_BOM_ROW> build_hierarchical_bom();
    [[nodiscard]] std::vector<eda::core::HIER_ERC_VIOLATION> build_hierarchical_erc();
    // 层次结构 Dock 的数据：按实例展开的图纸清单（深度优先前序）。
    [[nodiscard]] std::vector<HIERARCHY_TREE_ENTRY> build_hierarchy_tree_entries();
    void refresh_project_tree();
    void select_project_node(std::uint64_t node_id);
    bool save_schematic(DOCUMENT_CONTEXT* context, bool save_as);
    void sync_node_path(DOCUMENT_CONTEXT* context);

    // 项目辅助。
    [[nodiscard]] eda::core::ProjectNode* find_node(std::uint64_t node_id);
    [[nodiscard]] QString project_dir() const;
    [[nodiscard]] QString folder_relative_dir(std::uint64_t parent_id) const;
    [[nodiscard]] QString default_sheet_name(std::uint64_t parent_id) const;
    [[nodiscard]] bool validate_node_name(const QString& name, std::uint64_t parent_id,
                                          std::uint64_t exclude_id, QString* error) const;
    [[nodiscard]] static QString sanitize_file_name(const QString& name);
    [[nodiscard]] bool path_used_by_other_sheet(const std::string& relative_path,
                                                std::uint64_t exclude_id) const;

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
    // 打开（或聚焦到）符号库编辑器窗口。
    void open_symbol_editor();

    std::optional<eda::core::Project> m_project;
    bool m_project_dirty = false;
    std::uint64_t m_active_sheet_id = 0;
    // 层次下钻导航栈：记录进入子图纸前的图纸节点 id，用于“返回上层图纸”。
    std::vector<std::uint64_t> m_sheet_nav_stack;

    ToolController m_tools;
    DOCUMENT_MANAGER* m_documents = nullptr;
    // 符号库编辑器（独立窗口，按需创建，关闭后自动释放）。
    SYMBOL_EDITOR_WINDOW* m_symbol_editor = nullptr;
    QStackedWidget* m_document_stack = nullptr;
    QTabWidget* m_document_tabs = nullptr;
    QWidget* m_placeholder_page = nullptr;
    // 画布左右悬浮球与两侧停靠面板清单（隐藏前打开的 Dock 快照用于恢复）。
    PANEL_TOGGLE_BALL* m_left_toggle_ball = nullptr;
    PANEL_TOGGLE_BALL* m_right_toggle_ball = nullptr;
    QList<ads::CDockWidget*> m_left_panel_docks;
    QList<ads::CDockWidget*> m_right_panel_docks;
    QList<ads::CDockWidget*> m_left_hidden_docks;
    QList<ads::CDockWidget*> m_right_hidden_docks;

    ads::CDockManager* m_dock_manager = nullptr;
    ads::CDockWidget* m_canvas_dock = nullptr;
    ads::CDockWidget* m_project_dock = nullptr;
    ads::CDockWidget* m_property_dock = nullptr;
    ads::CDockWidget* m_filter_dock = nullptr;
    ads::CDockWidget* m_viewport_dock = nullptr;
    ads::CDockWidget* m_library_dock = nullptr;
    ads::CDockWidget* m_netlist_dock = nullptr;
    ads::CDockWidget* m_hierarchy_dock = nullptr;

    PROJECT_TREE_PANEL* m_project_tree_panel = nullptr;
    HIERARCHY_TREE_PANEL* m_hierarchy_panel = nullptr;
    SELECTION_FILTER_PANEL* m_selection_filter_panel = nullptr;
    GENERAL_PROPERTY_PANEL* m_general_property_panel = nullptr;
    VIEWPORT_PROPERTY_PANEL* m_view_port_panel = nullptr;
    COMPONENT_LIBRARY_PANEL* m_component_library_panel = nullptr;
    NETLIST_PANEL* m_netlist_panel = nullptr;
    QAction* m_netlist_action = nullptr;
    QActionGroup* m_page_size_group = nullptr;
    QList<QAction*> m_page_size_actions;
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
