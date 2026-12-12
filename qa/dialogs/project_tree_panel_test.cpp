#include "project_tree_model.h"
#include "project_tree_panel.h"

#include "core/io/schematic_json.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTreeView>
#include <gtest/gtest.h>

#include <filesystem>
#include <functional>

namespace {

std::filesystem::path to_path(const QString& path)
{
#ifdef _WIN32
    return std::filesystem::path(path.toStdWString());
#else
    return std::filesystem::path(path.toUtf8().constData());
#endif
}

} // namespace

class ProjectTreePanelTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        m_project.name = "Demo";
        m_project.file_path = to_path(QDir(m_dir.path()).filePath(QStringLiteral("demo.sedaproj")));
        m_project.next_node_id = 5;

        eda::core::ProjectNode folder;
        folder.id = 1;
        folder.type = eda::core::ProjectNodeType::Folder;
        folder.name = "Power";
        folder.expanded = true;

        eda::core::ProjectNode dcdc;
        dcdc.id = 2;
        dcdc.type = eda::core::ProjectNodeType::Schematic;
        dcdc.name = "DCDC";
        dcdc.path = "sheets/dcdc.json";
        folder.children.push_back(dcdc);

        eda::core::ProjectNode mcu;
        mcu.id = 3;
        mcu.type = eda::core::ProjectNodeType::Schematic;
        mcu.name = "MCU";
        mcu.path = "sheets/mcu.json";

        eda::core::ProjectNode opened;
        opened.id = 4;
        opened.type = eda::core::ProjectNodeType::Schematic;
        opened.name = "Opened";
        opened.path = "sheets/opened.json";

        m_project.roots = {folder, mcu, opened};
        m_project.active_sheet_id = 4;

        const QString sheets = QDir(m_dir.path()).filePath(QStringLiteral("sheets"));
        QDir().mkpath(sheets);
        eda::core::save_json(eda::core::Document{},
                             to_path(QDir(sheets).filePath(QStringLiteral("dcdc.json"))));
        eda::core::save_json(eda::core::Document{},
                             to_path(QDir(sheets).filePath(QStringLiteral("opened.json"))));

        m_panel.resize(400, 600);
        m_panel.set_project(&m_project, m_dir.path());
    }

    QTemporaryDir m_dir;
    eda::core::Project m_project;
    PROJECT_TREE_PANEL m_panel;
};

TEST_F(ProjectTreePanelTest, DisplaysProjectHierarchy)
{
    PROJECT_TREE_MODEL* model = m_panel.model();
    ASSERT_NE(model, nullptr);
    EXPECT_EQ(model->rowCount(QModelIndex()), 3);

    const QModelIndex folder = model->index_for_node(1);
    ASSERT_TRUE(folder.isValid());
    EXPECT_EQ(model->rowCount(folder), 1);

    const QModelIndex child = model->index(0, 0, folder);
    ASSERT_TRUE(child.isValid());
    EXPECT_EQ(child.data(PROJECT_TREE_MODEL::NodeIdRole).toULongLong(), 2u);
    EXPECT_EQ(child.data(Qt::DisplayRole).toString(), QStringLiteral("DCDC"));
}

TEST_F(ProjectTreePanelTest, DoubleClickSchematicRequestsOpen)
{
    bool received = false;
    PROJECT_TREE_COMMAND received_command = PROJECT_TREE_COMMAND::Refresh;
    std::uint64_t received_id = 0;
    QObject::connect(&m_panel, &PROJECT_TREE_PANEL::command_requested,
                     [&](PROJECT_TREE_COMMAND command, std::uint64_t node_id) {
                         received = true;
                         received_command = command;
                         received_id = node_id;
                     });

    const QModelIndex index = m_panel.model()->index_for_node(3);
    ASSERT_TRUE(index.isValid());
    m_panel.tree_view()->doubleClicked(index);

    EXPECT_TRUE(received);
    EXPECT_EQ(received_command, PROJECT_TREE_COMMAND::Open);
    EXPECT_EQ(received_id, 3u);
}

TEST_F(ProjectTreePanelTest, DoubleClickFolderTogglesExpansion)
{
    bool received = false;
    QObject::connect(&m_panel, &PROJECT_TREE_PANEL::command_requested,
                     [&](PROJECT_TREE_COMMAND, std::uint64_t) { received = true; });

    const QModelIndex folder = m_panel.model()->index_for_node(1);
    ASSERT_TRUE(folder.isValid());
    const bool was_expanded = m_panel.tree_view()->isExpanded(folder);
    m_panel.tree_view()->doubleClicked(folder);

    EXPECT_FALSE(received);
    EXPECT_EQ(m_panel.tree_view()->isExpanded(folder), !was_expanded);
    const auto* node = m_panel.model()->node_for_index(folder);
    ASSERT_NE(node, nullptr);
    EXPECT_EQ(node->expanded, !was_expanded);
}

TEST_F(ProjectTreePanelTest, OpenAndDirtyRolesReflectDocumentState)
{
    m_panel.set_node_state(4, true, true);
    const QModelIndex index = m_panel.model()->index_for_node(4);
    ASSERT_TRUE(index.isValid());
    EXPECT_TRUE(index.data(PROJECT_TREE_MODEL::OpenRole).toBool());
    EXPECT_TRUE(index.data(PROJECT_TREE_MODEL::DirtyRole).toBool());
    EXPECT_TRUE(index.data(Qt::DisplayRole).toString().endsWith(QLatin1Char('*')));

    m_panel.set_node_state(4, true, false);
    EXPECT_FALSE(index.data(PROJECT_TREE_MODEL::DirtyRole).toBool());
    EXPECT_FALSE(index.data(Qt::DisplayRole).toString().endsWith(QLatin1Char('*')));
}

TEST_F(ProjectTreePanelTest, MissingFileRoleFollowsFileSystem)
{
    const QModelIndex existing = m_panel.model()->index_for_node(2);
    const QModelIndex missing = m_panel.model()->index_for_node(3);
    ASSERT_TRUE(existing.isValid());
    ASSERT_TRUE(missing.isValid());
    EXPECT_FALSE(existing.data(PROJECT_TREE_MODEL::MissingFileRole).toBool());
    EXPECT_TRUE(missing.data(PROJECT_TREE_MODEL::MissingFileRole).toBool());
}

TEST_F(ProjectTreePanelTest, MissingFileIsHiddenWhenDocumentIsOpen)
{
    m_panel.set_node_state(3, true, false);
    const QModelIndex index = m_panel.model()->index_for_node(3);
    ASSERT_TRUE(index.isValid());
    EXPECT_FALSE(index.data(PROJECT_TREE_MODEL::MissingFileRole).toBool());
}
