#include "core/document.h"
#include "core/io/schematic_json.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace {

eda::core::SheetSymbol make_symbol(std::uint64_t sheet_id = 7)
{
    eda::core::SheetSymbol symbol;
    symbol.position = eda::core::Point2(10.0, 20.0);
    symbol.size = eda::core::Vector2(40.0, 25.0);
    symbol.name = "PowerA";
    symbol.sheet_path = "sheets/power.json";
    symbol.sheet_id = sheet_id;
    return symbol;
}

std::vector<eda::core::SheetEntry> make_entries()
{
    std::vector<eda::core::SheetEntry> entries;
    eda::core::SheetEntry vin;
    vin.position = eda::core::Point2(10.0, 40.0);
    vin.name = "VIN";
    vin.direction = eda::core::PortDirection::Input;
    entries.push_back(vin);

    eda::core::SheetEntry vout;
    vout.position = eda::core::Point2(10.0, 35.0);
    vout.name = "VOUT";
    vout.direction = eda::core::PortDirection::Output;
    entries.push_back(vout);
    return entries;
}

} // namespace

TEST(SheetSymbolTest, AddAssignsParentAndChildren)
{
    eda::core::Document document;
    const auto change = document.add_sheet_symbol(make_symbol(), make_entries());

    ASSERT_EQ(change.added.size(), 3u);
    const auto* symbol = document.find(change.added.front());
    ASSERT_NE(symbol, nullptr);
    ASSERT_NE(std::get_if<eda::core::SheetSymbol>(&symbol->entity), nullptr);

    const std::vector<eda::core::ObjectId> children = document.children_of(change.added.front());
    ASSERT_EQ(children.size(), 2u);
    for (const auto id : children) {
        const auto* entry = document.find(id);
        ASSERT_NE(entry, nullptr);
        const auto* value = std::get_if<eda::core::SheetEntry>(&entry->entity);
        ASSERT_NE(value, nullptr);
        EXPECT_EQ(value->parent_id, change.added.front());
    }
}

TEST(SheetSymbolTest, MoveAndRemoveCascadeToEntries)
{
    eda::core::Document document;
    const auto change = document.add_sheet_symbol(make_symbol(), make_entries());
    const eda::core::ObjectId symbol_id = change.added.front();
    const auto children = document.children_of(symbol_id);

    document.move(symbol_id, eda::core::Vector2(5.0, -5.0));
    const auto* symbol = document.find(symbol_id);
    ASSERT_NE(symbol, nullptr);
    EXPECT_DOUBLE_EQ(std::get<eda::core::SheetSymbol>(symbol->entity).position.x(), 15.0);

    const auto* first_entry = document.find(children.front());
    ASSERT_NE(first_entry, nullptr);
    EXPECT_DOUBLE_EQ(std::get<eda::core::SheetEntry>(first_entry->entity).position.x(), 15.0);

    document.remove(symbol_id);
    EXPECT_EQ(document.size(), 0u);
}

TEST(SheetSymbolTest, RejectsInvalidSheetId)
{
    eda::core::Document document;
    EXPECT_THROW(document.add_sheet_symbol(make_symbol(0), {}), std::invalid_argument);
}

TEST(SheetSymbolTest, JsonRoundTripPreservesHierarchy)
{
    eda::core::Document document;
    const auto change = document.add_sheet_symbol(make_symbol(42), make_entries());

    const std::string text = eda::core::to_json(document);
    EXPECT_NE(text.find("sheet_symbol"), std::string::npos);
    EXPECT_NE(text.find("sheet_entry"), std::string::npos);

    const eda::core::Document loaded = eda::core::from_json(text);
    ASSERT_EQ(loaded.size(), document.size());

    const auto* symbol = loaded.find(change.added.front());
    ASSERT_NE(symbol, nullptr);
    const auto* value = std::get_if<eda::core::SheetSymbol>(&symbol->entity);
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(value->name, "PowerA");
    EXPECT_EQ(value->sheet_id, 42u);
    EXPECT_EQ(value->sheet_path, "sheets/power.json");

    const auto children = loaded.children_of(change.added.front());
    ASSERT_EQ(children.size(), 2u);
    const auto* entry = loaded.find(children.front());
    ASSERT_NE(entry, nullptr);
    const auto* entry_value = std::get_if<eda::core::SheetEntry>(&entry->entity);
    ASSERT_NE(entry_value, nullptr);
    EXPECT_EQ(entry_value->direction, eda::core::PortDirection::Input);
}

TEST(SheetSymbolTest, ReadsVersion2FileWithoutHierarchyTypes)
{
    const std::string text = R"({
        "format": "simpleeda-schematic",
        "format_version": 2,
        "next_id": 2,
        "objects": [
            {
                "id": 1,
                "type": "line",
                "start": {"x": 0.0, "y": 0.0},
                "end": {"x": 1.0, "y": 1.0},
                "style": {"stroke_color": 4278190080, "fill_color": 0, "line_width": 0.2},
                "visible": true,
                "locked": false
            }
        ]
    })";

    const eda::core::Document document = eda::core::from_json(text);
    EXPECT_EQ(document.size(), 1u);
}
