#include "project_tree_model.h"

#include <QBrush>
#include <QColor>
#include <QFileInfo>
#include <QFont>
#include <QIcon>
#include <algorithm>
#include <filesystem>

namespace {

QString path_to_qstring(const std::filesystem::path& path)
{
#ifdef _WIN32
    return QString::fromStdWString(path.wstring());
#else
    return QString::fromStdString(path.string());
#endif
}

std::filesystem::path qstring_to_path(const QString& path)
{
#ifdef _WIN32
    return std::filesystem::path(path.toStdWString());
#else
    return std::filesystem::path(path.toUtf8().constData());
#endif
}

int row_of(const std::vector<eda::core::ProjectNode>& siblings, std::uint64_t id)
{
    for (std::size_t index = 0; index < siblings.size(); ++index) {
        if (siblings[index].id == id) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

} // namespace

PROJECT_TREE_MODEL::PROJECT_TREE_MODEL(QObject* parent)
    : QAbstractItemModel(parent)
{
}

void PROJECT_TREE_MODEL::set_project(eda::core::Project* project, const QString& project_dir)
{
    beginResetModel();
    m_project = project;
    m_project_dir = project_dir;
    m_open.clear();
    m_dirty.clear();
    m_missing.clear();
    if (m_project != nullptr) {
        collect_missing(m_project->roots);
    }
    endResetModel();
}

void PROJECT_TREE_MODEL::set_project_dir(const QString& project_dir)
{
    if (m_project_dir == project_dir) {
        return;
    }
    m_project_dir = project_dir;
    refresh_file_state();
}

void PROJECT_TREE_MODEL::reload()
{
    if (m_project == nullptr) {
        return;
    }
    beginResetModel();
    m_missing.clear();
    collect_missing(m_project->roots);
    endResetModel();
}

void PROJECT_TREE_MODEL::set_node_state(std::uint64_t sheet_id, bool open, bool dirty)
{
    if (sheet_id == 0) {
        return;
    }
    m_open[sheet_id] = open;
    m_dirty[sheet_id] = dirty;
    const QModelIndex changed = index_for_node(sheet_id);
    if (changed.isValid()) {
        emit dataChanged(changed, changed);
    }
}

void PROJECT_TREE_MODEL::clear_node_states()
{
    m_open.clear();
    m_dirty.clear();
    emit_state_changed(QModelIndex());
}

void PROJECT_TREE_MODEL::refresh_file_state()
{
    if (m_project == nullptr) {
        return;
    }
    m_missing.clear();
    collect_missing(m_project->roots);
    emit_state_changed(QModelIndex());
}

bool PROJECT_TREE_MODEL::project_saved() const
{
    return m_project != nullptr && !m_project->file_path.empty();
}

QModelIndex PROJECT_TREE_MODEL::index_for_node(std::uint64_t id) const
{
    if (m_project == nullptr || id == 0) {
        return {};
    }
    const auto find_in = [this, id](const auto& self, const QModelIndex& parent) -> QModelIndex {
        const int count = rowCount(parent);
        for (int index = 0; index < count; ++index) {
            const QModelIndex current = this->index(index, 0, parent);
            const auto* node = node_for_index(current);
            if (node == nullptr) {
                continue;
            }
            if (node->id == id) {
                return current;
            }
            if (const QModelIndex nested = self(self, current); nested.isValid()) {
                return nested;
            }
        }
        return {};
    };
    return find_in(find_in, QModelIndex());
}

eda::core::ProjectNode* PROJECT_TREE_MODEL::node_for_index(const QModelIndex& index) const
{
    if (!index.isValid()) {
        return nullptr;
    }
    return static_cast<eda::core::ProjectNode*>(index.internalPointer());
}

PROJECT_TREE_MODEL::NODE_FLAGS PROJECT_TREE_MODEL::node_flags(const QModelIndex& index) const
{
    NODE_FLAGS flags;
    if (m_project == nullptr || !index.isValid()) {
        return flags;
    }
    const eda::core::ProjectNode* node = node_for_index(index);
    if (node == nullptr) {
        return flags;
    }
    flags.folder = node->type == eda::core::ProjectNodeType::Folder;
    flags.schematic = !flags.folder;
    const auto open = m_open.find(node->id);
    flags.is_open = open != m_open.end() && open->second;
    const auto dirty = m_dirty.find(node->id);
    flags.is_dirty = dirty != m_dirty.end() && dirty->second;
    flags.project_saved = project_saved();
    if (flags.schematic) {
        flags.file_exists = !is_missing(node->id);
        flags.file_writable =
            flags.file_exists && QFileInfo(absolute_path(*node)).isWritable();
    } else {
        flags.file_exists = true;
    }
    return flags;
}

QString PROJECT_TREE_MODEL::absolute_path(const eda::core::ProjectNode& node) const
{
    if (m_project == nullptr || node.path.empty()) {
        return {};
    }
    std::filesystem::path base;
    if (!m_project_dir.isEmpty()) {
        base = qstring_to_path(m_project_dir);
    } else if (!m_project->file_path.empty()) {
        base = m_project->file_path.parent_path();
    }
    return path_to_qstring((base / std::filesystem::path(node.path)).lexically_normal());
}

bool PROJECT_TREE_MODEL::is_missing(std::uint64_t node_id) const
{
    const auto iterator = m_missing.find(node_id);
    return iterator != m_missing.end() && iterator->second;
}

QModelIndex PROJECT_TREE_MODEL::index(int row, int column, const QModelIndex& parent) const
{
    if (m_project == nullptr || row < 0 || column != 0) {
        return {};
    }
    if (!parent.isValid()) {
        if (row >= static_cast<int>(m_project->roots.size())) {
            return {};
        }
        return createIndex(row, column, &m_project->roots[static_cast<std::size_t>(row)]);
    }
    auto* parent_node = static_cast<eda::core::ProjectNode*>(parent.internalPointer());
    if (parent_node == nullptr || parent_node->type != eda::core::ProjectNodeType::Folder) {
        return {};
    }
    if (row >= static_cast<int>(parent_node->children.size())) {
        return {};
    }
    return createIndex(row, column, &parent_node->children[static_cast<std::size_t>(row)]);
}

QModelIndex PROJECT_TREE_MODEL::parent(const QModelIndex& index) const
{
    if (m_project == nullptr || !index.isValid()) {
        return {};
    }
    const auto* node = static_cast<const eda::core::ProjectNode*>(index.internalPointer());
    if (node == nullptr) {
        return {};
    }
    const eda::core::ProjectNode* parent_node = eda::core::find_parent(*m_project, node->id);
    if (parent_node == nullptr) {
        return {};
    }
    const eda::core::ProjectNode* grand_parent =
        eda::core::find_parent(*m_project, parent_node->id);
    const std::vector<eda::core::ProjectNode>& siblings =
        grand_parent != nullptr ? grand_parent->children : m_project->roots;
    const int row = row_of(siblings, parent_node->id);
    if (row < 0) {
        return {};
    }
    return createIndex(row, 0, const_cast<eda::core::ProjectNode*>(parent_node));
}

int PROJECT_TREE_MODEL::rowCount(const QModelIndex& parent) const
{
    if (m_project == nullptr) {
        return 0;
    }
    if (!parent.isValid()) {
        return static_cast<int>(m_project->roots.size());
    }
    const auto* node = static_cast<const eda::core::ProjectNode*>(parent.internalPointer());
    if (node == nullptr || node->type != eda::core::ProjectNodeType::Folder) {
        return 0;
    }
    return static_cast<int>(node->children.size());
}

int PROJECT_TREE_MODEL::columnCount(const QModelIndex&) const
{
    return 1;
}

QVariant PROJECT_TREE_MODEL::data(const QModelIndex& index, int role) const
{
    const eda::core::ProjectNode* node = node_for_index(index);
    if (m_project == nullptr || node == nullptr) {
        return {};
    }
    const bool open = m_open.count(node->id) != 0 && m_open.at(node->id);
    const bool dirty = m_dirty.count(node->id) != 0 && m_dirty.at(node->id);
    const bool schematic = node->type == eda::core::ProjectNodeType::Schematic;
    // 尚未落盘的新建图纸处于打开状态，不视为“文件缺失”，避免新建即告警。
    const bool missing = schematic && is_missing(node->id) && !open;

    switch (role) {
    case Qt::DisplayRole:
    case Qt::EditRole: {
        QString text = QString::fromStdString(node->name);
        if (dirty) {
            text += QStringLiteral(" *");
        }
        return text;
    }
    case Qt::DecorationRole:
        if (!schematic) {
            return QIcon(QStringLiteral(":/icon/folder.svg"));
        }
        return QIcon(missing ? QStringLiteral(":/icon/warning.svg")
                             : QStringLiteral(":/icon/schematic.svg"));
    case Qt::FontRole:
        if (open) {
            QFont font;
            font.setBold(true);
            return font;
        }
        return {};
    case Qt::ForegroundRole:
        if (missing) {
            return QBrush(QColor(0xC0, 0x39, 0x2B));
        }
        return {};
    case Qt::ToolTipRole: {
        if (!schematic) {
            return QString::fromStdString(node->name);
        }
        QStringList lines;
        lines << absolute_path(*node);
        if (missing) {
            lines << QObject::tr("文件不存在");
        }
        if (open) {
            lines << QObject::tr("已在标签页中打开");
        }
        return lines.join(QStringLiteral("\n"));
    }
    case NodeIdRole:
        return QVariant::fromValue<qulonglong>(node->id);
    case NodeTypeRole:
        return static_cast<int>(node->type);
    case RelativePathRole:
        return QString::fromStdString(node->path);
    case AbsolutePathRole:
        return absolute_path(*node);
    case OpenRole:
        return open;
    case DirtyRole:
        return dirty;
    case MissingFileRole:
        return missing;
    default:
        return {};
    }
}

Qt::ItemFlags PROJECT_TREE_MODEL::flags(const QModelIndex& index) const
{
    if (!index.isValid()) {
        return Qt::NoItemFlags;
    }
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

void PROJECT_TREE_MODEL::collect_missing(const std::vector<eda::core::ProjectNode>& nodes)
{
    for (const eda::core::ProjectNode& node : nodes) {
        if (node.type == eda::core::ProjectNodeType::Schematic) {
            m_missing[node.id] = !file_exists(node);
        }
        collect_missing(node.children);
    }
}

void PROJECT_TREE_MODEL::emit_state_changed(const QModelIndex& parent)
{
    const int count = rowCount(parent);
    if (count <= 0) {
        return;
    }
    emit dataChanged(index(0, 0, parent), index(count - 1, 0, parent));
    for (int row = 0; row < count; ++row) {
        emit_state_changed(index(row, 0, parent));
    }
}

bool PROJECT_TREE_MODEL::file_exists(const eda::core::ProjectNode& node) const
{
    const QString path = absolute_path(node);
    return !path.isEmpty() && QFileInfo::exists(path);
}
