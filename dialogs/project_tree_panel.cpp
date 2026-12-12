#include "project_tree_panel.h"

#include <QAction>
#include <QFont>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QTreeView>
#include <QVBoxLayout>

PROJECT_TREE_PANEL::PROJECT_TREE_PANEL(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(4);

    m_project_label = new QLabel(this);
    QFont title_font = m_project_label->font();
    title_font.setBold(true);
    m_project_label->setFont(title_font);
    layout->addWidget(m_project_label);

    auto* buttons = new QHBoxLayout;
    m_new_project_button = new QPushButton(tr("新建项目"), this);
    m_open_project_button = new QPushButton(tr("打开项目…"), this);
    buttons->addWidget(m_new_project_button);
    buttons->addWidget(m_open_project_button);
    buttons->addStretch(1);
    layout->addLayout(buttons);

    m_model = new PROJECT_TREE_MODEL(this);
    m_tree = new QTreeView(this);
    m_tree->setModel(m_model);
    m_tree->setHeaderHidden(true);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->installEventFilter(this);
    layout->addWidget(m_tree, 1);

    connect(m_tree, &QTreeView::doubleClicked, this, &PROJECT_TREE_PANEL::on_double_clicked);
    connect(m_tree, &QWidget::customContextMenuRequested, this,
            &PROJECT_TREE_PANEL::show_context_menu);
    connect(m_new_project_button, &QPushButton::clicked, this,
            &PROJECT_TREE_PANEL::new_project_requested);
    connect(m_open_project_button, &QPushButton::clicked, this,
            &PROJECT_TREE_PANEL::open_project_requested);
    connect(m_model, &QAbstractItemModel::modelReset, this,
            [this] { apply_expanded_state(QModelIndex()); });
    connect(m_tree, &QTreeView::expanded, this, [this](const QModelIndex& index) {
        if (auto* node = m_model->node_for_index(index)) {
            node->expanded = true;
        }
    });
    connect(m_tree, &QTreeView::collapsed, this, [this](const QModelIndex& index) {
        if (auto* node = m_model->node_for_index(index)) {
            node->expanded = false;
        }
    });

    update_project_header();
}

void PROJECT_TREE_PANEL::set_project(eda::core::Project* project, const QString& project_dir)
{
    m_model->set_project(project, project_dir);
    apply_expanded_state(QModelIndex());
    update_project_header();
}

void PROJECT_TREE_PANEL::clear_project()
{
    m_model->set_project(nullptr, QString());
    update_project_header();
}

void PROJECT_TREE_PANEL::set_node_state(std::uint64_t sheet_id, bool open, bool dirty)
{
    m_model->set_node_state(sheet_id, open, dirty);
}

void PROJECT_TREE_PANEL::clear_node_states()
{
    m_model->clear_node_states();
}

void PROJECT_TREE_PANEL::refresh_files()
{
    m_model->refresh_file_state();
}

void PROJECT_TREE_PANEL::refresh_project_header()
{
    update_project_header();
}

void PROJECT_TREE_PANEL::expand_all()
{
    m_tree->expandAll();
}

void PROJECT_TREE_PANEL::collapse_all()
{
    m_tree->collapseAll();
}

void PROJECT_TREE_PANEL::select_node(std::uint64_t id)
{
    const QModelIndex index = m_model->index_for_node(id);
    if (!index.isValid()) {
        return;
    }
    m_tree->setCurrentIndex(index);
    m_tree->scrollTo(index);
    m_tree->setFocus();
}

QModelIndex PROJECT_TREE_PANEL::current_index() const
{
    return m_tree->currentIndex();
}

std::uint64_t PROJECT_TREE_PANEL::current_node_id() const
{
    const QModelIndex index = m_tree->currentIndex();
    if (!index.isValid()) {
        return 0;
    }
    return index.data(PROJECT_TREE_MODEL::NodeIdRole).toULongLong();
}

bool PROJECT_TREE_PANEL::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_tree && event->type() == QEvent::KeyPress) {
        auto* key_event = static_cast<QKeyEvent*>(event);
        const std::uint64_t node_id = current_node_id();
        switch (key_event->key()) {
        case Qt::Key_F2:
            if (node_id != 0) {
                emit command_requested(PROJECT_TREE_COMMAND::Rename, node_id);
                return true;
            }
            break;
        case Qt::Key_Delete:
            if (node_id != 0) {
                emit command_requested(
                    key_event->modifiers().testFlag(Qt::ShiftModifier)
                        ? PROJECT_TREE_COMMAND::DeleteFile
                        : PROJECT_TREE_COMMAND::RemoveFromProject,
                    node_id);
                return true;
            }
            break;
        case Qt::Key_F5:
            emit command_requested(PROJECT_TREE_COMMAND::Refresh, 0);
            return true;
        case Qt::Key_Return:
        case Qt::Key_Enter: {
            const QModelIndex index = m_tree->currentIndex();
            if (index.isValid()) {
                on_double_clicked(index);
            }
            return true;
        }
        case Qt::Key_Menu:
            show_context_menu(m_tree->visualRect(m_tree->currentIndex()).center());
            return true;
        case Qt::Key_F10:
            if (key_event->modifiers().testFlag(Qt::ShiftModifier)) {
                show_context_menu(m_tree->visualRect(m_tree->currentIndex()).center());
                return true;
            }
            break;
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void PROJECT_TREE_PANEL::on_double_clicked(const QModelIndex& index)
{
    if (!index.isValid()) {
        return;
    }
    eda::core::ProjectNode* node = m_model->node_for_index(index);
    if (node == nullptr) {
        return;
    }
    if (node->type == eda::core::ProjectNodeType::Folder) {
        m_tree->setExpanded(index, !m_tree->isExpanded(index));
        node->expanded = m_tree->isExpanded(index);
        return;
    }
    emit command_requested(PROJECT_TREE_COMMAND::Open, node->id);
}

void PROJECT_TREE_PANEL::show_context_menu(const QPoint& pos)
{
    const QModelIndex index = m_tree->indexAt(pos);
    const QPoint global_pos = m_tree->viewport()->mapToGlobal(pos);
    if (!index.isValid()) {
        m_tree->clearSelection();
        m_tree->setCurrentIndex(QModelIndex());
        build_blank_menu(global_pos);
        return;
    }
    if (!m_tree->selectionModel()->isSelected(index)) {
        m_tree->setCurrentIndex(index);
    }
    build_node_menu(index, global_pos);
}

void PROJECT_TREE_PANEL::build_node_menu(const QModelIndex& index, const QPoint& global_pos)
{
    const PROJECT_TREE_MODEL::NODE_FLAGS flags = m_model->node_flags(index);
    const std::uint64_t node_id = index.data(PROJECT_TREE_MODEL::NodeIdRole).toULongLong();
    // 原理图节点上的“新建原理图”落在其父节点；顶层图纸的父节点为项目根（id 为 0）。
    const QModelIndex parent_index = index.parent();
    const std::uint64_t parent_id =
        parent_index.isValid() ? parent_index.data(PROJECT_TREE_MODEL::NodeIdRole).toULongLong()
                               : 0;
    const bool missing = index.data(PROJECT_TREE_MODEL::MissingFileRole).toBool();
    const QString need_project_save = tr("项目尚未保存，请先保存项目");
    const QIcon schematic_icon(QStringLiteral(":/icon/schematic.svg"));
    const QIcon folder_icon(QStringLiteral(":/icon/folder.svg"));

    QMenu menu(this);
    if (flags.folder) {
        add_command(&menu, tr("新建原理图"), PROJECT_TREE_COMMAND::NewSchematic, node_id,
                    flags.project_saved, need_project_save, schematic_icon);
        add_command(&menu, tr("新建文件夹"), PROJECT_TREE_COMMAND::NewFolder, node_id, true, {},
                    folder_icon);
        menu.addSeparator();
        add_command(&menu, tr("重命名"), PROJECT_TREE_COMMAND::Rename, node_id, true);
        add_command(&menu, tr("从项目移除"), PROJECT_TREE_COMMAND::RemoveFromProject, node_id,
                    true);
        menu.addSeparator();
        add_command(&menu, tr("全部展开"), PROJECT_TREE_COMMAND::ExpandAll, node_id, true);
        add_command(&menu, tr("全部折叠"), PROJECT_TREE_COMMAND::CollapseAll, node_id, true);
        menu.addSeparator();
        add_command(&menu, tr("在资源管理器中显示"), PROJECT_TREE_COMMAND::RevealInExplorer,
                    node_id, flags.project_saved, need_project_save, folder_icon);
    } else if (missing) {
        add_command(&menu, tr("重新定位文件…"), PROJECT_TREE_COMMAND::Relocate, node_id, true);
        add_command(&menu, tr("创建空白图纸"), PROJECT_TREE_COMMAND::CreateBlank, node_id, true);
        menu.addSeparator();
        add_command(&menu, tr("新建原理图"), PROJECT_TREE_COMMAND::NewSchematic, parent_id,
                    flags.project_saved, need_project_save, schematic_icon);
        add_command(&menu, tr("从项目移除"), PROJECT_TREE_COMMAND::RemoveFromProject, node_id,
                    true);
        menu.addSeparator();
        add_command(&menu, tr("在资源管理器中显示父目录"),
                    PROJECT_TREE_COMMAND::RevealInExplorer, node_id, true, {}, folder_icon);
    } else if (flags.is_open) {
        add_command(&menu, tr("切换到标签页"), PROJECT_TREE_COMMAND::Activate, node_id, true);
        add_command(&menu, tr("关闭图纸标签页"), PROJECT_TREE_COMMAND::Close, node_id, true);
        menu.addSeparator();
        add_command(&menu, tr("保存"), PROJECT_TREE_COMMAND::Save, node_id, true);
        add_command(&menu, tr("另存为…"), PROJECT_TREE_COMMAND::SaveAs, node_id, true);
        menu.addSeparator();
        add_command(&menu, tr("新建原理图"), PROJECT_TREE_COMMAND::NewSchematic, parent_id,
                    flags.project_saved, need_project_save, schematic_icon);
        add_command(&menu, tr("重命名"), PROJECT_TREE_COMMAND::Rename, node_id, true);
        add_command(&menu, tr("从项目移除"), PROJECT_TREE_COMMAND::RemoveFromProject, node_id,
                    true);
        add_command(&menu, tr("删除文件并从项目移除"), PROJECT_TREE_COMMAND::DeleteFile, node_id,
                    flags.file_exists && flags.file_writable,
                    flags.file_exists ? tr("文件只读或不可写") : tr("文件不存在"));
        menu.addSeparator();
        add_command(&menu, tr("在资源管理器中显示"), PROJECT_TREE_COMMAND::RevealInExplorer,
                    node_id, flags.file_exists, tr("路径不存在"), folder_icon);
        add_command(&menu, tr("复制文件路径"), PROJECT_TREE_COMMAND::CopyPath, node_id, true);
    } else {
        add_command(&menu, tr("打开"), PROJECT_TREE_COMMAND::Open, node_id, true, {},
                    schematic_icon);
        menu.addSeparator();
        add_command(&menu, tr("新建原理图"), PROJECT_TREE_COMMAND::NewSchematic, parent_id,
                    flags.project_saved, need_project_save, schematic_icon);
        add_command(&menu, tr("重命名"), PROJECT_TREE_COMMAND::Rename, node_id, true);
        add_command(&menu, tr("从项目移除"), PROJECT_TREE_COMMAND::RemoveFromProject, node_id,
                    true);
        add_command(&menu, tr("删除文件并从项目移除"), PROJECT_TREE_COMMAND::DeleteFile, node_id,
                    flags.file_exists && flags.file_writable,
                    flags.file_exists ? tr("文件只读或不可写") : tr("文件不存在"));
        menu.addSeparator();
        add_command(&menu, tr("在资源管理器中显示"), PROJECT_TREE_COMMAND::RevealInExplorer,
                    node_id, flags.file_exists, tr("路径不存在"), folder_icon);
        add_command(&menu, tr("复制文件路径"), PROJECT_TREE_COMMAND::CopyPath, node_id, true);
    }
    menu.exec(global_pos);
}

void PROJECT_TREE_PANEL::build_blank_menu(const QPoint& global_pos)
{
    const bool has_project = m_model->project() != nullptr;
    const bool saved = m_model->project_saved();
    const QString need_project_save = tr("项目尚未保存，请先保存项目");
    const QString need_project = tr("未打开项目");
    const QIcon schematic_icon(QStringLiteral(":/icon/schematic.svg"));
    const QIcon folder_icon(QStringLiteral(":/icon/folder.svg"));

    QMenu menu(this);
    add_command(&menu, tr("新建原理图"), PROJECT_TREE_COMMAND::NewSchematic, 0,
                has_project && saved, has_project ? need_project_save : need_project,
                schematic_icon);
    add_command(&menu, tr("新建文件夹"), PROJECT_TREE_COMMAND::NewFolder, 0, has_project,
                need_project, folder_icon);
    menu.addSeparator();
    add_command(&menu, tr("全部展开"), PROJECT_TREE_COMMAND::ExpandAll, 0, has_project);
    add_command(&menu, tr("全部折叠"), PROJECT_TREE_COMMAND::CollapseAll, 0, has_project);
    add_command(&menu, tr("刷新"), PROJECT_TREE_COMMAND::Refresh, 0, has_project);
    menu.addSeparator();
    add_command(&menu, tr("保存项目"), PROJECT_TREE_COMMAND::SaveProject, 0, has_project,
                need_project);
    add_command(&menu, tr("全部保存"), PROJECT_TREE_COMMAND::SaveAll, 0, has_project,
                need_project);
    menu.addSeparator();
    add_command(&menu, tr("在资源管理器中打开项目目录"),
                PROJECT_TREE_COMMAND::RevealInExplorer, 0, saved, need_project_save, folder_icon);
    add_command(&menu, tr("项目属性…"), PROJECT_TREE_COMMAND::ProjectProperties, 0, has_project,
                need_project);
    menu.addSeparator();
    add_command(&menu, tr("关闭项目"), PROJECT_TREE_COMMAND::CloseProject, 0, has_project,
                need_project);
    menu.exec(global_pos);
}

QAction* PROJECT_TREE_PANEL::add_command(QMenu* menu, const QString& text,
                                         PROJECT_TREE_COMMAND command, std::uint64_t node_id,
                                         bool enabled, const QString& disabled_reason,
                                         const QIcon& icon)
{
    QAction* action = menu->addAction(icon, text);
    action->setEnabled(enabled);
    if (!enabled && !disabled_reason.isEmpty()) {
        action->setStatusTip(disabled_reason);
        action->setToolTip(disabled_reason);
    }
    if (enabled) {
        connect(action, &QAction::triggered, this,
                [this, command, node_id] { emit command_requested(command, node_id); });
    }
    return action;
}

void PROJECT_TREE_PANEL::apply_expanded_state(const QModelIndex& parent)
{
    const int count = m_model->rowCount(parent);
    for (int row = 0; row < count; ++row) {
        const QModelIndex index = m_model->index(row, 0, parent);
        const auto* node = m_model->node_for_index(index);
        if (node == nullptr) {
            continue;
        }
        m_tree->setExpanded(index, node->expanded);
        apply_expanded_state(index);
    }
}

void PROJECT_TREE_PANEL::update_project_header()
{
    const eda::core::Project* project = m_model->project();
    if (project == nullptr) {
        m_project_label->setText(tr("未打开项目"));
        m_project_label->setToolTip(QString());
        m_new_project_button->setVisible(true);
        m_open_project_button->setVisible(true);
        return;
    }
    QString name = QString::fromStdString(project->name);
    if (name.isEmpty()) {
        name = tr("未命名项目");
    }
    m_project_label->setText(name);
    m_project_label->setToolTip(project->file_path.empty()
                                    ? tr("项目尚未保存")
                                    : QString::fromStdWString(project->file_path.wstring()));
    m_new_project_button->setVisible(false);
    m_open_project_button->setVisible(false);
}
