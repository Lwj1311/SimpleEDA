#ifndef PROJECT_TREE_PANEL_H
#define PROJECT_TREE_PANEL_H

#include "project_tree_model.h"

#include <QIcon>
#include <QWidget>
#include <cstdint>

class QAction;
class QLabel;
class QMenu;
class QTreeView;
class QPushButton;

// 项目树命令：面板只负责收集用户意图，具体执行由主窗口完成。
enum class PROJECT_TREE_COMMAND {
    Open,
    Activate,
    Close,
    Save,
    SaveAs,
    NewSchematic,
    NewFolder,
    Rename,
    RemoveFromProject,
    DeleteFile,
    RevealInExplorer,
    CopyPath,
    Relocate,
    CreateBlank,
    ProjectProperties,
    SaveProject,
    SaveAll,
    CloseProject,
    Refresh,
    ExpandAll,
    CollapseAll,
};

// 左侧“项目”面板：项目名称 + 树视图，提供右键菜单与双击打开图纸。
class PROJECT_TREE_PANEL : public QWidget {
    Q_OBJECT
public:
    explicit PROJECT_TREE_PANEL(QWidget* parent = nullptr);

    [[nodiscard]] PROJECT_TREE_MODEL* model() const { return m_model; }
    [[nodiscard]] QTreeView* tree_view() const { return m_tree; }

    void set_project(eda::core::Project* project, const QString& project_dir);
    void clear_project();
    void set_node_state(std::uint64_t sheet_id, bool open, bool dirty);
    void clear_node_states();
    void refresh_files();
    void refresh_project_header();
    void expand_all();
    void collapse_all();
    void select_node(std::uint64_t id);
    [[nodiscard]] QModelIndex current_index() const;
    [[nodiscard]] std::uint64_t current_node_id() const;

signals:
    void command_requested(PROJECT_TREE_COMMAND command, std::uint64_t node_id);
    void new_project_requested();
    void open_project_requested();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void on_double_clicked(const QModelIndex& index);
    void show_context_menu(const QPoint& pos);
    void build_node_menu(const QModelIndex& index, const QPoint& global_pos);
    void build_blank_menu(const QPoint& global_pos);
    QAction* add_command(QMenu* menu, const QString& text, PROJECT_TREE_COMMAND command,
                         std::uint64_t node_id, bool enabled,
                         const QString& disabled_reason = {}, const QIcon& icon = {});
    void apply_expanded_state(const QModelIndex& parent);
    void update_project_header();

    PROJECT_TREE_MODEL* m_model = nullptr;
    QTreeView* m_tree = nullptr;
    QLabel* m_project_label = nullptr;
    QPushButton* m_new_project_button = nullptr;
    QPushButton* m_open_project_button = nullptr;
};

#endif // PROJECT_TREE_PANEL_H
