// 符号编辑器数据层测试：整库装载、section 独立撤销栈、结构操作与脏标记。

#include "symbol_editor_model.h"

#include <gtest/gtest.h>

#include <QString>

using eda::core::DocumentKind;
using eda::core::Point2;
using eda::core::SectionSuffixStyle;
using eda::core::SymbolClass;
using eda::core::SymbolDefinition;
using eda::core::SymbolLibrary;
using eda::core::SymbolSection;

namespace {

SymbolDefinition make_part(const std::string& id, const std::string& name,
                           std::vector<std::string> section_names)
{
    SymbolDefinition symbol;
    symbol.symbol_class = SymbolClass::Part;
    symbol.symbol_id = id;
    symbol.name = name;
    symbol.reference_prefix = "U";
    for (const std::string& section_name : section_names) {
        SymbolSection section;
        section.name = section_name;
        symbol.sections.push_back(section);
    }
    return symbol;
}

SymbolDefinition make_power()
{
    SymbolDefinition symbol;
    symbol.symbol_class = SymbolClass::Power;
    symbol.symbol_id = "power.gnd";
    symbol.name = "GND";
    symbol.value = "GND";
    symbol.sections.push_back(SymbolSection{});
    return symbol;
}

} // namespace

TEST(SymbolEditorModelTest, LoadBuildsOneEditorPerSection)
{
    SymbolLibrary library;
    library.symbols.push_back(make_part("device.opamp", "OPAMP", {"A", "B"}));
    library.symbols.push_back(make_power());

    SYMBOL_EDITOR_MODEL model;
    model.load_library(library);

    ASSERT_EQ(model.symbol_count(), 2);
    EXPECT_EQ(model.section_count(0), 2);
    EXPECT_EQ(model.section_name(0, 0), QStringLiteral("A"));
    EXPECT_EQ(model.section_name(0, 1), QStringLiteral("B"));
    EXPECT_EQ(model.section_count(1), 1);

    // 空 section 压成空文档，且处于 Symbol 模式（允许无父对象的 Pin）。
    for (int symbol = 0; symbol < model.symbol_count(); ++symbol) {
        for (int section = 0; section < model.section_count(symbol); ++section) {
            EXPECT_TRUE(model.section_editor(symbol, section).document().empty());
            EXPECT_EQ(model.section_editor(symbol, section).document().kind(),
                      DocumentKind::Symbol);
        }
    }
    EXPECT_FALSE(model.is_dirty());
}

TEST(SymbolEditorModelTest, SectionsKeepSeparateUndoStacks)
{
    SymbolLibrary library;
    library.symbols.push_back(make_part("device.opamp", "OPAMP", {"A", "B"}));

    SYMBOL_EDITOR_MODEL model;
    model.load_library(library);

    EditorController& first = model.section_editor(0, 0);
    EditorController& second = model.section_editor(0, 1);

    first.add_line(Point2(0.0, 0.0), Point2(5.0, 0.0));
    ASSERT_EQ(first.document().size(), 1u);
    EXPECT_EQ(second.document().size(), 0u);

    // 空栈上的撤销/重做不应影响另一个 section。
    second.undo();
    second.redo();
    EXPECT_EQ(first.document().size(), 1u);

    first.undo();
    EXPECT_EQ(first.document().size(), 0u);
    EXPECT_EQ(second.document().size(), 0u);
}

TEST(SymbolEditorModelTest, CollectsEditedSectionsIntoLibrary)
{
    SymbolLibrary library;
    library.symbols.push_back(make_part("device.opamp", "OPAMP", {"A", "B"}));

    SYMBOL_EDITOR_MODEL model;
    model.load_library(library);

    model.section_editor(0, 0).add_rectangle(Point2(0.0, 0.0), Point2(10.0, 8.0));
    model.section_editor(0, 1).add_line(Point2(0.0, 0.0), Point2(0.0, 2.54));

    const SymbolLibrary saved = model.to_library();
    ASSERT_EQ(saved.symbols.size(), 1u);
    ASSERT_EQ(saved.symbols[0].sections.size(), 2u);
    EXPECT_EQ(saved.symbols[0].sections[0].name, "A");
    EXPECT_EQ(saved.symbols[0].sections[0].body.size(), 1u);
    EXPECT_EQ(saved.symbols[0].sections[1].name, "B");
    EXPECT_EQ(saved.symbols[0].sections[1].body.size(), 1u);
    EXPECT_EQ(saved.symbols[0].symbol_id, "device.opamp");
}

TEST(SymbolEditorModelTest, AddSectionCopiesContentAndPicksNextName)
{
    SymbolLibrary library;
    library.symbols.push_back(make_part("device.opamp", "OPAMP", {"A"}));

    SYMBOL_EDITOR_MODEL model;
    model.load_library(library);
    model.section_editor(0, 0).add_line(Point2(0.0, 0.0), Point2(5.0, 5.0));

    model.add_section(0, 0);

    ASSERT_EQ(model.section_count(0), 2);
    EXPECT_EQ(model.section_name(0, 1), QStringLiteral("B"));
    EXPECT_EQ(model.section_editor(0, 1).document().size(), 1u);

    // 复制后两份内容互不共享：改副本不影响原 section。
    model.section_editor(0, 1).add_line(Point2(0.0, 0.0), Point2(1.0, 1.0));
    EXPECT_EQ(model.section_editor(0, 0).document().size(), 1u);
    EXPECT_EQ(model.section_editor(0, 1).document().size(), 2u);
}

TEST(SymbolEditorModelTest, NumberSuffixUsesDigits)
{
    SymbolLibrary library;
    SymbolDefinition symbol = make_part("device.opamp", "OPAMP", {"1"});
    symbol.suffix_style = SectionSuffixStyle::Number;
    library.symbols.push_back(symbol);

    SYMBOL_EDITOR_MODEL model;
    model.load_library(library);
    model.add_section(0);

    EXPECT_EQ(model.section_name(0, 1), QStringLiteral("2"));
    EXPECT_TRUE(model.section_editor(0, 1).document().empty());
}

TEST(SymbolEditorModelTest, LastSectionCannotBeRemoved)
{
    SymbolLibrary library;
    library.symbols.push_back(make_part("device.opamp", "OPAMP", {"A", "B"}));

    SYMBOL_EDITOR_MODEL model;
    model.load_library(library);

    EXPECT_TRUE(model.remove_section(0, 1));
    ASSERT_EQ(model.section_count(0), 1);
    EXPECT_FALSE(model.remove_section(0, 0));
    EXPECT_FALSE(model.remove_section(0, 7));
    EXPECT_EQ(model.section_count(0), 1);
}

TEST(SymbolEditorModelTest, RemoveSymbolErasesIt)
{
    SymbolLibrary library;
    library.symbols.push_back(make_part("device.opamp", "OPAMP", {"A"}));
    library.symbols.push_back(make_power());

    SYMBOL_EDITOR_MODEL model;
    model.load_library(library);
    model.remove_symbol(0);

    ASSERT_EQ(model.symbol_count(), 1);
    EXPECT_EQ(model.definition(0).symbol_class, SymbolClass::Power);
    EXPECT_TRUE(model.symbols_of_class(SymbolClass::Part).empty());
    EXPECT_EQ(model.symbols_of_class(SymbolClass::Power), std::vector<int>{0});
}

TEST(SymbolEditorModelTest, DirtyFollowsStructureAndSectionEdits)
{
    SymbolLibrary library;
    library.symbols.push_back(make_part("device.opamp", "OPAMP", {"A"}));

    SYMBOL_EDITOR_MODEL model;
    model.load_library(library);
    EXPECT_FALSE(model.is_dirty());

    model.section_editor(0, 0).add_line(Point2(0.0, 0.0), Point2(1.0, 0.0));
    EXPECT_TRUE(model.is_dirty());

    model.mark_saved();
    EXPECT_FALSE(model.is_dirty());

    model.add_section(0);
    EXPECT_TRUE(model.is_dirty());

    model.mark_saved();
    EXPECT_FALSE(model.is_dirty());
}