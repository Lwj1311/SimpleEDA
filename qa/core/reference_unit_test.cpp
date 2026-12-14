// P7 位号模型测试：显示位号、单元分配、JSON 往返、电源命名与 BOM 排除。

#include "core/bom.h"
#include "core/connectivity.h"
#include "core/document.h"
#include "core/io/schematic_json.h"

#include <gtest/gtest.h>

#include <string>

using namespace eda::core;

namespace {

Component make_unit(const std::string& reference, std::uint32_t section,
                    std::uint32_t section_count, SectionSuffixStyle style,
                    const std::string& symbol = "device.opamp")
{
    Component component;
    component.reference = reference;
    component.value = "OPAMP";
    component.symbol = symbol;
    component.section = section;
    component.section_count = section_count;
    component.section_suffix = style;
    return component;
}

Pin make_power_pin(const std::string& name, const Point2& position)
{
    Pin pin;
    pin.position = position;
    pin.name = name;
    pin.number = "1";
    pin.electrical_type = PinElectricalType::Power;
    pin.orientation = PinOrientation::Right;
    pin.length = 2.54;
    return pin;
}

} // namespace

TEST(ReferenceLabelTest, SingleSectionKeepsBaseReference)
{
    Component component = make_unit("R1", 0, 1, SectionSuffixStyle::Letter);
    EXPECT_EQ(reference_label(component), "R1");
}

TEST(ReferenceLabelTest, LetterSuffixFollowsTwentySixBase)
{
    Component component = make_unit("U1", 0, 4, SectionSuffixStyle::Letter);
    EXPECT_EQ(reference_label(component), "U1A");
    component.section = 1;
    EXPECT_EQ(reference_label(component), "U1B");
    component.section = 25;
    EXPECT_EQ(reference_label(component), "U1Z");
    component.section = 26;
    EXPECT_EQ(reference_label(component), "U1AA");
}

TEST(ReferenceLabelTest, NumberSuffixUsesDash)
{
    Component component = make_unit("U1", 0, 3, SectionSuffixStyle::Number);
    EXPECT_EQ(reference_label(component), "U1-1");
    component.section = 2;
    EXPECT_EQ(reference_label(component), "U1-3");
}

TEST(UnitAllocationTest, AllocatesNewBaseThenReusesForSecondUnit)
{
    Document document;
    const auto first = document.allocate_unit("U", "device.opamp", 0, 2);
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(first->reference, "U1");
    EXPECT_EQ(first->section, 0u);

    document.add_component(make_unit(first->reference, first->section, 2,
                                     SectionSuffixStyle::Letter),
                           {});

    const auto second = document.allocate_unit("U", "device.opamp", 1, 2);
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->reference, "U1");
    EXPECT_EQ(second->section, 1u);

    document.add_component(make_unit(second->reference, second->section, 2,
                                     SectionSuffixStyle::Letter),
                           {});

    // 两个单元都占满后再放，得到新的基位号。
    const auto third = document.allocate_unit("U", "device.opamp", 0, 2);
    ASSERT_TRUE(third.has_value());
    EXPECT_EQ(third->reference, "U2");
    EXPECT_EQ(third->section, 0u);
}

TEST(UnitAllocationTest, RejectsOutOfRangeSection)
{
    Document document;
    EXPECT_FALSE(document.allocate_unit("U", "device.opamp", 2, 2).has_value());
    EXPECT_FALSE(document.allocate_free_unit("U", "device.opamp", 0).has_value());
}

TEST(UnitAllocationTest, FreeUnitPicksFirstGap)
{
    Document document;
    document.add_component(make_unit("U1", 0, 3, SectionSuffixStyle::Letter), {});
    document.add_component(make_unit("U1", 2, 3, SectionSuffixStyle::Letter), {});

    const auto assignment = document.allocate_free_unit("U", "device.opamp", 3);
    ASSERT_TRUE(assignment.has_value());
    EXPECT_EQ(assignment->reference, "U1");
    EXPECT_EQ(assignment->section, 1u);
}

TEST(UnitAllocationTest, DifferentSymbolsGetNewBaseReference)
{
    Document document;
    document.add_component(make_unit("U1", 0, 2, SectionSuffixStyle::Letter, "device.and"), {});

    // 基位号与符号绑定：别的符号不能借用 U1 的第二个单元，得到新基位号，
    // 但仍按调用方指定的单元号放置。
    const auto assignment = document.allocate_unit("U", "device.opamp", 1, 2);
    ASSERT_TRUE(assignment.has_value());
    EXPECT_EQ(assignment->reference, "U2");
    EXPECT_EQ(assignment->section, 1u);
}

TEST(UnitJsonTest, SectionFieldsRoundTrip)
{
    Document document;
    Component component = make_unit("U1", 1, 2, SectionSuffixStyle::Number);
    component.position = Point2(10.0, 20.0);
    document.add_component(component, {});

    const std::string text = to_json(document);
    const Document restored = from_json(text);

    const Component* found = nullptr;
    for (const auto& [id, object] : restored.objects()) {
        (void)id;
        if (const auto* value = std::get_if<Component>(&object.entity)) {
            found = value;
        }
    }
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->reference, "U1");
    EXPECT_EQ(found->section, 1u);
    EXPECT_EQ(found->section_count, 2u);
    EXPECT_EQ(found->section_suffix, SectionSuffixStyle::Number);
    EXPECT_EQ(reference_label(*found), "U1-2");
}

TEST(UnitJsonTest, MissingFieldsDefaultToSingleUnit)
{
    Document document;
    Component component;
    component.reference = "R1";
    component.value = "10k";
    document.add_component(component, {});

    std::string text = to_json(document);
    // 模拟旧文件：删掉三个多单元字段。
    for (const std::string key : {"\"section\":", "\"section_count\":", "\"section_suffix\":"}) {
        const auto position = text.find(key);
        ASSERT_NE(position, std::string::npos) << key;
        const auto end = text.find('\n', position);
        text.erase(position, end == std::string::npos ? std::string::npos : end - position);
    }

    const Document restored = from_json(text);
    for (const auto& [id, object] : restored.objects()) {
        (void)id;
        if (const auto* value = std::get_if<Component>(&object.entity)) {
            EXPECT_EQ(value->section, 0u);
            EXPECT_EQ(value->section_count, 1u);
            EXPECT_EQ(value->section_suffix, SectionSuffixStyle::Letter);
        }
    }
}

TEST(PowerNamingTest, PowerSymbolNamesConnectedNet)
{
    Document document;
    Component symbol;
    symbol.reference.clear();
    symbol.value = "GND";
    symbol.symbol = "power.gnd";
    document.add_component(symbol, {make_power_pin("GND", Point2(0, 0))});

    document.add(Entity{Wire{Point2(0, 0), Point2(10, 0)}});
    document.add(Entity{Wire{Point2(10, 0), Point2(10, 5)}});

    Component load;
    load.reference = "R9";
    load.value = "1k";
    Pin pin;
    pin.position = Point2(10, 5);
    pin.number = "1";
    document.add_component(load, {pin});

    const Netlist netlist = derive_netlist(document);
    ASSERT_FALSE(netlist.nets.empty());
    bool found = false;
    for (const Net& net : netlist.nets) {
        if (net.power_texts.empty()) {
            continue;
        }
        EXPECT_EQ(net.name, "GND");
        found = true;
    }
    EXPECT_TRUE(found);
    EXPECT_TRUE(netlist.label_conflicts.empty());
}

TEST(PowerNamingTest, ExplicitLabelWinsAndConflictReported)
{
    Document document;
    Component symbol;
    symbol.reference.clear();
    symbol.value = "GND";
    const ObjectId symbol_id =
        document.add_component(symbol, {make_power_pin("GND", Point2(0, 0))}).added.front();
    (void)symbol_id;

    document.add(Entity{Wire{Point2(0, 0), Point2(10, 0)}});
    document.add(Entity{NetLabel{Point2(0, 0), "AGND", 0.0}});

    const Netlist netlist = derive_netlist(document);
    ASSERT_FALSE(netlist.nets.empty());
    EXPECT_EQ(netlist.nets.front().name, "AGND");
    ASSERT_EQ(netlist.label_conflicts.size(), 1u);
    EXPECT_NE(netlist.label_conflicts.front().find("GND"), std::string::npos);
}

TEST(PowerSymbolBomTest, PowerSymbolsAreExcluded)
{
    Document document;
    Component resistor;
    resistor.reference = "R1";
    resistor.value = "10k";
    resistor.footprint = "0603";
    document.add_component(resistor, {});

    Component power;
    power.value = "GND";
    document.add_component(power, {make_power_pin("GND", Point2(0, 0))});

    const auto rows = derive_bom(document);
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows.front().references, std::vector<std::string>({"R1"}));
}