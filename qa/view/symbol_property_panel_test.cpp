// 符号属性面板测试：字段装载/回读、类别专属字段与图框入口列表。

#include "symbol_property_panel.h"

#include <gtest/gtest.h>

#include <QApplication>

using eda::core::FrameEdge;
using eda::core::FrameEntry;
using eda::core::PortDirection;
using eda::core::SectionSuffixStyle;
using eda::core::SymbolClass;
using eda::core::SymbolDefinition;
using eda::core::UnitKind;

TEST(SymbolPropertyPanelTest, PartFieldsRoundTrip)
{
    SymbolDefinition definition;
    definition.symbol_class = SymbolClass::Part;
    definition.symbol_id = "device.opamp";
    definition.name = "OPAMP";
    definition.category = "Amplifier";
    definition.reference_prefix = "U";
    definition.unit_kind = UnitKind::Heterogeneous;
    definition.suffix_style = SectionSuffixStyle::Number;

    SYMBOL_PROPERTY_PANEL panel;
    panel.show_definition(definition);

    const SymbolDefinition round_trip = panel.current_definition();
    EXPECT_EQ(round_trip.symbol_id, definition.symbol_id);
    EXPECT_EQ(round_trip.name, definition.name);
    EXPECT_EQ(round_trip.category, definition.category);
    EXPECT_EQ(round_trip.reference_prefix, definition.reference_prefix);
    EXPECT_EQ(round_trip.unit_kind, UnitKind::Heterogeneous);
    EXPECT_EQ(round_trip.suffix_style, SectionSuffixStyle::Number);
}

TEST(SymbolPropertyPanelTest, PowerKeepsValue)
{
    SymbolDefinition definition;
    definition.symbol_class = SymbolClass::Power;
    definition.symbol_id = "power.gnd";
    definition.name = "GND";
    definition.value = "GND";

    SYMBOL_PROPERTY_PANEL panel;
    panel.show_definition(definition);
    EXPECT_EQ(panel.current_definition().value, "GND");
}

TEST(SymbolPropertyPanelTest, PortKeepsDirection)
{
    SymbolDefinition definition;
    definition.symbol_class = SymbolClass::Port;
    definition.symbol_id = "port.in";
    definition.name = "IN";
    definition.port_direction = PortDirection::Bidirectional;

    SYMBOL_PROPERTY_PANEL panel;
    panel.show_definition(definition);
    EXPECT_EQ(panel.current_definition().port_direction, PortDirection::Bidirectional);
}

TEST(SymbolPropertyPanelTest, FrameEntriesRoundTrip)
{
    SymbolDefinition definition;
    definition.symbol_class = SymbolClass::SheetFrame;
    definition.symbol_id = "frame.a4";
    definition.name = "A4";
    FrameEntry entry;
    entry.name = "CLK";
    entry.direction = PortDirection::Output;
    entry.edge = FrameEdge::Top;
    entry.offset = 12.5;
    definition.frame_entries.push_back(entry);

    SYMBOL_PROPERTY_PANEL panel;
    panel.show_definition(definition);

    const SymbolDefinition round_trip = panel.current_definition();
    ASSERT_EQ(round_trip.frame_entries.size(), 1u);
    EXPECT_EQ(round_trip.frame_entries[0].name, "CLK");
    EXPECT_EQ(round_trip.frame_entries[0].direction, PortDirection::Output);
    EXPECT_EQ(round_trip.frame_entries[0].edge, FrameEdge::Top);
    EXPECT_NEAR(round_trip.frame_entries[0].offset, 12.5, 1e-9);
}