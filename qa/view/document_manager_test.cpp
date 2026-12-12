#include "document_manager.h"

#include "core/geometry.h"
#include "core/io/schematic_json.h"
#include "editor_controller.h"
#include "tool_manager.h"

#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTabWidget>
#include <gtest/gtest.h>

#include <filesystem>
#include <memory>

namespace {

std::filesystem::path to_path(const QString& path)
{
#ifdef _WIN32
    return std::filesystem::path(path.toStdWString());
#else
    return std::filesystem::path(path.toUtf8().constData());
#endif
}

QString create_sheet_file(const QString& dir, const QString& name)
{
    const QString path = QDir(dir).filePath(name);
    eda::core::save_json(eda::core::Document{}, to_path(path));
    return path;
}

} // namespace

class DocumentManagerTest : public ::testing::Test {
protected:
    void SetUp() override { m_manager = new DOCUMENT_MANAGER(m_tools, &m_tabs); }
    void TearDown() override { delete m_manager; }

    QTemporaryDir m_dir;
    QTabWidget m_tabs;
    ToolController m_tools;
    DOCUMENT_MANAGER* m_manager = nullptr;
};

TEST_F(DocumentManagerTest, SamePathOnlyOpensOnce)
{
    const QString path = create_sheet_file(m_dir.path(), QStringLiteral("a.json"));
    DOCUMENT_CONTEXT* first = m_manager->open_sheet(1, QStringLiteral("A"), path);
    ASSERT_NE(first, nullptr);
    DOCUMENT_CONTEXT* second = m_manager->open_sheet(2, QStringLiteral("A copy"), path);
    EXPECT_EQ(first, second);
    EXPECT_EQ(m_tabs.count(), 1);
    EXPECT_EQ(m_manager->contexts().size(), 1u);
}

TEST_F(DocumentManagerTest, FindsContextBySheetId)
{
    const QString path = create_sheet_file(m_dir.path(), QStringLiteral("a.json"));
    DOCUMENT_CONTEXT* context = m_manager->open_sheet(7, QStringLiteral("A"), path);
    ASSERT_NE(context, nullptr);
    EXPECT_EQ(m_manager->find_by_sheet(7), context);
    EXPECT_EQ(m_manager->find_by_sheet(8), nullptr);
    EXPECT_EQ(m_manager->find_by_sheet(0), nullptr);
}

TEST_F(DocumentManagerTest, ClosingActiveActivatesNeighbor)
{
    const QString path_a = create_sheet_file(m_dir.path(), QStringLiteral("a.json"));
    const QString path_b = create_sheet_file(m_dir.path(), QStringLiteral("b.json"));
    DOCUMENT_CONTEXT* a = m_manager->open_sheet(1, QStringLiteral("A"), path_a);
    DOCUMENT_CONTEXT* b = m_manager->open_sheet(2, QStringLiteral("B"), path_b);
    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);

    m_manager->activate(a);
    ASSERT_EQ(m_manager->active(), a);
    ASSERT_TRUE(m_manager->close(a, &m_tabs));
    EXPECT_EQ(m_manager->active(), b);
    EXPECT_EQ(m_tabs.count(), 1);
}

TEST_F(DocumentManagerTest, SaveAllSavesOnlyDirtyDocuments)
{
    const QString path_a = create_sheet_file(m_dir.path(), QStringLiteral("a.json"));
    const QString path_b = create_sheet_file(m_dir.path(), QStringLiteral("b.json"));
    DOCUMENT_CONTEXT* a = m_manager->open_sheet(1, QStringLiteral("A"), path_a);
    DOCUMENT_CONTEXT* b = m_manager->open_sheet(2, QStringLiteral("B"), path_b);
    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);
    ASSERT_FALSE(a->is_dirty());

    a->editor().add_line(eda::core::Point2(0.0, 0.0), eda::core::Point2(10.0, 0.0));
    ASSERT_TRUE(a->is_dirty());
    ASSERT_FALSE(b->is_dirty());

    ASSERT_TRUE(m_manager->save_all(&m_tabs));
    EXPECT_FALSE(a->is_dirty());
    EXPECT_FALSE(b->is_dirty());
    EXPECT_NO_THROW((void)eda::core::load_json(to_path(path_a)));
}

TEST_F(DocumentManagerTest, DirtyStatePropagatesThroughSignal)
{
    const QString path = create_sheet_file(m_dir.path(), QStringLiteral("a.json"));
    DOCUMENT_CONTEXT* context = m_manager->open_sheet(1, QStringLiteral("A"), path);
    ASSERT_NE(context, nullptr);

    int dirty_signals = 0;
    QObject::connect(m_manager, &DOCUMENT_MANAGER::context_dirty_changed,
                     [&dirty_signals](DOCUMENT_CONTEXT*) { ++dirty_signals; });
    context->editor().add_line(eda::core::Point2(0.0, 0.0), eda::core::Point2(5.0, 0.0));
    EXPECT_GT(dirty_signals, 0);
    EXPECT_TRUE(context->is_dirty());
}

TEST_F(DocumentManagerTest, CloseAllClosesEveryDocument)
{
    const QString path_a = create_sheet_file(m_dir.path(), QStringLiteral("a.json"));
    const QString path_b = create_sheet_file(m_dir.path(), QStringLiteral("b.json"));
    ASSERT_NE(m_manager->open_sheet(1, QStringLiteral("A"), path_a), nullptr);
    ASSERT_NE(m_manager->open_sheet(2, QStringLiteral("B"), path_b), nullptr);

    EXPECT_TRUE(m_manager->close_all(&m_tabs));
    EXPECT_EQ(m_tabs.count(), 0);
    EXPECT_EQ(m_manager->active(), nullptr);
    EXPECT_TRUE(m_manager->contexts().empty());
}

TEST_F(DocumentManagerTest, CreateSheetUsesGivenPath)
{
    const QString path = QDir(m_dir.path()).filePath(QStringLiteral("new.json"));
    DOCUMENT_CONTEXT* context = m_manager->create_sheet(3, QStringLiteral("New"), path);
    ASSERT_NE(context, nullptr);
    EXPECT_EQ(context->absolute_path(), path);
    EXPECT_EQ(context->editor().file_path(), path);
    EXPECT_FALSE(QFileInfo::exists(path));
}
