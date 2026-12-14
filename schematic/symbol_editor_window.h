#ifndef SYMBOL_EDITOR_WINDOW_H
#define SYMBOL_EDITOR_WINDOW_H

// 符号库编辑器窗口：左树（四类根节点）、中央 section 标签页（每页一个符号画布）、
// 右侧属性面板占位、底部状态栏。数据层见 SYMBOL_EDITOR_MODEL。

#include "symbol_editor_model.h"

#include <QMainWindow>
#include <QString>
#include <map>
#include <utility>

class QLabel;
class QTabWidget;
class QToolBar;
class QTreeWidget;
class QTreeWidgetItem;
class CANVAS_SHOW;
class GENERAL_PROPERTY_PANEL;
class SYMBOL_PROPERTY_PANEL;
class ToolController;

class SYMBOL_EDITOR_WINDOW : public QMainWindow {
    Q_OBJECT
public:
    explicit SYMBOL_EDITOR_WINDOW(QWidget* parent = nullptr);
    ~SYMBOL_EDITOR_WINDOW() override;

    SYMBOL_EDITOR_MODEL& model() { return m_model; }

    void new_library();
    bool open_library(const QString& path, QString* error = nullptr);
    // 保存到当前路径；没有路径时返回 false，由调用方走另存为。
    bool save_library(QString* error = nullptr);
    bool save_library_as(const QString& path, QString* error = nullptr);

    // 当前活动 section（无选中时返回 false）。
    [[nodiscard]] bool current_section(int* symbol_index, int* section_index) const;

signals:
    void library_changed();

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    struct TabEntry {
        int symbol_index = -1;
        int section_index = -1;
        CANVAS_SHOW* canvas = nullptr;
        ToolController* tools = nullptr;
    };

    void build_ui();
    void build_menus();
    void build_toolbar();
    void rebuild_toolbar(ToolController& tools);
    void rebuild_tree();
    void refresh_window_title();
    // 显示某个 section：复用已有标签页，没有则创建画布与工具控制器。
    void show_section(int symbol_index, int section_index);
    void on_tree_current_changed(QTreeWidgetItem* current, QTreeWidgetItem* previous);
    void add_symbol_interactive();
    void rename_symbol_interactive();
    void add_section_interactive();
    void remove_section_interactive();
    void remove_symbol_interactive();
    void clear_tabs();
    void update_status_coordinates(double x_mm, double y_mm);
    [[nodiscard]] TabEntry* find_tab(int symbol_index, int section_index);
    [[nodiscard]] EditorController* active_editor();
    [[nodiscard]] CANVAS_SHOW* active_canvas();

    SYMBOL_EDITOR_MODEL m_model;
    QTreeWidget* m_tree = nullptr;
    QTabWidget* m_tabs = nullptr;
    QToolBar* m_toolbar = nullptr;
    QTabWidget* m_property_tabs = nullptr;
    SYMBOL_PROPERTY_PANEL* m_properties = nullptr;
    GENERAL_PROPERTY_PANEL* m_object_properties = nullptr;
    QLabel* m_status_coordinates = nullptr;

    // 标签页按 (symbol, section) 复用，切换符号不会丢失工具与视图状态。
    std::map<std::pair<int, int>, TabEntry> m_tab_entries;
    int m_tree_symbol = -1;
    int m_tree_section = -1;
};

#endif