#ifndef PROJECT_TREE_MODEL_H
#define PROJECT_TREE_MODEL_H

#include "core/project.h"

#include <QAbstractItemModel>
#include <QString>
#include <cstdint>
#include <map>
#include <vector>

// 项目树模型：结构来自 eda::core::Project，打开/脏/缺失状态由外部同步。
class PROJECT_TREE_MODEL : public QAbstractItemModel {
    Q_OBJECT
public:
    enum Roles {
        NodeIdRole = Qt::UserRole + 1,
        NodeTypeRole,
        RelativePathRole,
        AbsolutePathRole,
        OpenRole,
        DirtyRole,
        MissingFileRole,
    };

    struct NODE_FLAGS {
        bool folder = false;
        bool schematic = false;
        bool is_open = false;
        bool is_dirty = false;
        bool file_exists = false;
        bool file_writable = false;
        bool project_saved = false;
    };

    explicit PROJECT_TREE_MODEL(QObject* parent = nullptr);

    void set_project(eda::core::Project* project, const QString& project_dir);
    void set_project_dir(const QString& project_dir);
    void reload();

    void set_node_state(std::uint64_t sheet_id, bool open, bool dirty);
    void clear_node_states();
    // 重新检查所有原理图文件是否存在，并刷新缺失状态。
    void refresh_file_state();

    [[nodiscard]] eda::core::Project* project() const { return m_project; }
    [[nodiscard]] QString project_dir() const { return m_project_dir; }
    [[nodiscard]] bool project_saved() const;
    [[nodiscard]] QModelIndex index_for_node(std::uint64_t id) const;
    [[nodiscard]] eda::core::ProjectNode* node_for_index(const QModelIndex& index) const;
    [[nodiscard]] NODE_FLAGS node_flags(const QModelIndex& index) const;
    [[nodiscard]] QString absolute_path(const eda::core::ProjectNode& node) const;
    [[nodiscard]] bool is_missing(std::uint64_t node_id) const;

    QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override;
    QModelIndex parent(const QModelIndex& index) const override;
    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;

private:
    void collect_missing(const std::vector<eda::core::ProjectNode>& nodes);
    void emit_state_changed(const QModelIndex& parent);
    [[nodiscard]] bool file_exists(const eda::core::ProjectNode& node) const;

    eda::core::Project* m_project = nullptr;
    QString m_project_dir;
    std::map<std::uint64_t, bool> m_open;
    std::map<std::uint64_t, bool> m_dirty;
    std::map<std::uint64_t, bool> m_missing;
};

#endif // PROJECT_TREE_MODEL_H
