#include <gtest/gtest.h>

#include "component_library.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QString>
#include <algorithm>

namespace {

const COMPONENT_TEMPLATE* find_template(const QString& symbol_id)
{
    const auto& templates = component_templates();
    const auto iterator = std::find_if(templates.begin(), templates.end(),
                                       [&symbol_id](const COMPONENT_TEMPLATE& item) {
                                           return item.symbol_id == symbol_id;
                                       });
    return iterator == templates.end() ? nullptr : &*iterator;
}

} // namespace

TEST(ComponentLibraryIoTest, ExportThenImportRestoresImportedSymbol)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString path = QDir(directory.path()).filePath(QStringLiteral("library.json"));

    QString error;
    ASSERT_TRUE(export_component_library(path, &error)) << error.toStdString();

    // 导入自己导出的文件：symbol_id 相同时按覆盖合并，不应产生重复项。
    const std::size_t before = component_templates().size();
    ASSERT_TRUE(import_component_library(path, &error)) << error.toStdString();
    EXPECT_EQ(component_templates().size(), before);

    const COMPONENT_TEMPLATE* resistor = find_template(QStringLiteral("builtin.resistor"));
    ASSERT_NE(resistor, nullptr);
    EXPECT_EQ(resistor->name, QStringLiteral("电阻"));
    EXPECT_EQ(resistor->reference_prefix, QStringLiteral("R"));
    EXPECT_EQ(resistor->prototype.symbol, QStringLiteral("builtin.resistor"));
    EXPECT_EQ(resistor->prototype.value, "10k");
    ASSERT_EQ(resistor->pins.size(), 2u);
    EXPECT_EQ(resistor->pins[0].number, "1");
}

TEST(ComponentLibraryIoTest, ImportFailureReportsErrorAndKeepsLibrary)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString path = QDir(directory.path()).filePath(QStringLiteral("broken.json"));

    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write("{ not json");
    file.close();

    const std::size_t before = component_templates().size();
    QString error;
    EXPECT_FALSE(import_component_library(path, &error));
    EXPECT_FALSE(error.isEmpty());
    EXPECT_EQ(component_templates().size(), before);
}

TEST(ComponentLibraryIoTest, ExportFailureReportsError)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString path =
        QDir(directory.path()).filePath(QStringLiteral("missing/sub/library.json"));

    QString error;
    EXPECT_FALSE(export_component_library(path, &error));
    EXPECT_FALSE(error.isEmpty());
}
