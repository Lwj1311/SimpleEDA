#include <gtest/gtest.h>

#include "component_library.h"
#include "core/symbol_library.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QString>
#include <algorithm>
#include <string>
#include <vector>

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

namespace {

eda::core::SymbolPin symbol_pin(const std::string& number, double x, double y,
                                eda::core::PinElectricalType type =
                                    eda::core::PinElectricalType::Passive)
{
    eda::core::SymbolPin pin;
    pin.number = number;
    pin.name = number;
    pin.position = eda::core::Point2(x, y);
    pin.electrical_type = type;
    return pin;
}

eda::core::SymbolDefinition make_symbol(eda::core::SymbolClass symbol_class,
                                        const std::string& id, std::size_t sections)
{
    eda::core::SymbolDefinition symbol;
    symbol.symbol_class = symbol_class;
    symbol.symbol_id = id;
    symbol.name = QString::fromStdString(id).toStdString();
    symbol.category = "QA";
    symbol.reference_prefix = "U";
    for (std::size_t index = 0; index < sections; ++index) {
        eda::core::SymbolSection section;
        section.name = "S" + std::to_string(index);
        section.body.push_back(
            {eda::core::Line{eda::core::Point2(0.0, 0.0), eda::core::Point2(5.0, 0.0)},
             eda::core::Style{}});
        section.pins.push_back(symbol_pin(std::to_string(index + 1),
                                          static_cast<double>(index), 0.0));
        symbol.sections.push_back(std::move(section));
    }
    return symbol;
}

// 清掉 QA 用的临时模板，避免污染其他用例。
class ScopedFlattenTemplates {
public:
    ~ScopedFlattenTemplates()
    {
        auto& library = component_templates();
        library.erase(std::remove_if(library.begin(), library.end(),
                                     [](const COMPONENT_TEMPLATE& item) {
                                         return item.symbol_id.startsWith(QStringLiteral("qa.flatten"));
                                     }),
                      library.end());
    }
};

} // namespace

TEST(ComponentLibraryFlattenTest, PartYieldsOneTemplatePerSection)
{
    eda::core::SymbolLibrary library;
    eda::core::SymbolDefinition symbol = make_symbol(eda::core::SymbolClass::Part, "qa.flatten.opamp", 2);
    symbol.suffix_style = eda::core::SectionSuffixStyle::Number;
    symbol.value = "LM358";
    library.symbols.push_back(symbol);

    const FLATTEN_RESULT result = flatten_symbol_library(library);
    ASSERT_EQ(result.templates.size(), 2u);
    EXPECT_EQ(result.skipped_ports, 0);
    EXPECT_EQ(result.skipped_frames, 0);
    for (std::size_t index = 0; index < result.templates.size(); ++index) {
        const COMPONENT_TEMPLATE& item = result.templates[index];
        EXPECT_EQ(item.symbol_id, QStringLiteral("qa.flatten.opamp"));
        EXPECT_EQ(item.section, static_cast<std::uint32_t>(index));
        EXPECT_EQ(item.section_count, 2u);
        EXPECT_EQ(item.section_suffix, eda::core::SectionSuffixStyle::Number);
        EXPECT_EQ(item.prototype.value, "LM358");
        EXPECT_EQ(item.prototype.symbol, "qa.flatten.opamp");
        EXPECT_FALSE(item.power);
        ASSERT_EQ(item.pins.size(), 1u);
        EXPECT_EQ(item.pins.front().number, std::to_string(index + 1));
        ASSERT_EQ(item.prototype.body_shapes().size(), 1u);
    }
}

TEST(ComponentLibraryFlattenTest, PortAndFrameSymbolsAreSkippedWithSummary)
{
    eda::core::SymbolLibrary library;
    library.symbols.push_back(make_symbol(eda::core::SymbolClass::Part, "qa.flatten.part", 1));
    library.symbols.push_back(make_symbol(eda::core::SymbolClass::Port, "qa.flatten.port", 1));
    library.symbols.push_back(
        make_symbol(eda::core::SymbolClass::SheetFrame, "qa.flatten.frame", 1));

    const FLATTEN_RESULT result = flatten_symbol_library(library);
    ASSERT_EQ(result.templates.size(), 1u);
    EXPECT_EQ(result.skipped_ports, 1);
    EXPECT_EQ(result.skipped_frames, 1);
    ASSERT_FALSE(result.notes.empty());
    EXPECT_NE(result.notes.front().toStdString().find("1 个端口符号"), std::string::npos);
}

TEST(ComponentLibraryFlattenTest, PowerSymbolBecomesSinglePowerTemplate)
{
    eda::core::SymbolLibrary library;
    eda::core::SymbolDefinition symbol = make_symbol(eda::core::SymbolClass::Power, "qa.flatten.gnd", 1);
    symbol.value = "GND";
    symbol.sections.front().pins = {
        symbol_pin("1", 0.0, 0.0, eda::core::PinElectricalType::Power)};
    library.symbols.push_back(symbol);

    const FLATTEN_RESULT result = flatten_symbol_library(library);
    ASSERT_EQ(result.templates.size(), 1u);
    const COMPONENT_TEMPLATE& item = result.templates.front();
    EXPECT_TRUE(item.power);
    EXPECT_EQ(item.section_count, 1u);
    EXPECT_EQ(item.prototype.value, "GND");
    ASSERT_EQ(item.pins.size(), 1u);
    EXPECT_EQ(item.pins.front().electrical_type, eda::core::PinElectricalType::Power);
}

TEST(ComponentLibraryFlattenTest, MergeOverwritesSameSymbolAndSection)
{
    ScopedFlattenTemplates guard;
    eda::core::SymbolLibrary library;
    library.symbols.push_back(make_symbol(eda::core::SymbolClass::Part, "qa.flatten.merge", 2));
    merge_component_templates(flatten_symbol_library(library).templates);

    const auto count_of = [](const QString& id) {
        return std::count_if(component_templates().begin(), component_templates().end(),
                             [&id](const COMPONENT_TEMPLATE& item) {
                                 return item.symbol_id == id;
                             });
    };
    EXPECT_EQ(count_of(QStringLiteral("qa.flatten.merge")), 2);

    // 同 symbol 同 section 再合并：覆盖而不是追加。
    std::vector<COMPONENT_TEMPLATE> again = flatten_symbol_library(library).templates;
    again.front().prototype.value = "OPA2192";
    merge_component_templates(std::move(again));
    EXPECT_EQ(count_of(QStringLiteral("qa.flatten.merge")), 2);

    const auto iterator = std::find_if(component_templates().begin(), component_templates().end(),
                                       [](const COMPONENT_TEMPLATE& item) {
                                           return item.symbol_id == QStringLiteral("qa.flatten.merge") &&
                                                  item.section == 0;
                                       });
    ASSERT_NE(iterator, component_templates().end());
    EXPECT_EQ(iterator->prototype.value, "OPA2192");
}

TEST(ComponentLibraryFlattenTest, ExportImportPreservesMultiUnitSections)
{
    ScopedFlattenTemplates guard;
    eda::core::SymbolLibrary library;
    library.symbols.push_back(make_symbol(eda::core::SymbolClass::Part, "qa.flatten.round", 2));
    merge_component_templates(flatten_symbol_library(library).templates);

    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString path = QDir(directory.path()).filePath(QStringLiteral("units.json"));
    QString error;
    ASSERT_TRUE(export_component_library(path, &error)) << error.toStdString();
    ASSERT_TRUE(import_component_library(path, &error)) << error.toStdString();

    std::vector<std::uint32_t> sections;
    for (const COMPONENT_TEMPLATE& item : component_templates()) {
        if (item.symbol_id == QStringLiteral("qa.flatten.round")) {
            sections.push_back(item.section);
        }
    }
    ASSERT_EQ(sections.size(), 2u);
    EXPECT_EQ(sections[0], 0u);
    EXPECT_EQ(sections[1], 1u);
}
