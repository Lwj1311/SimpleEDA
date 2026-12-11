#include <gtest/gtest.h>

#include "core/erc.h"

using namespace eda::core;

namespace {

Component make_component(const std::string& reference)
{
    Component component;
    component.reference = reference;
    return component;
}

Pin make_pin(const Point2& position, const std::string& number = "1")
{
    Pin pin;
    pin.position = position;
    pin.number = number;
    return pin;
}

} // namespace

TEST(ErcTest, CleanDocumentHasNoViolations)
{
    Document document;
    document.add_component(make_component("R1"), {make_pin(Point2(0, 0))});
    document.add_component(make_component("R2"), {make_pin(Point2(20, 0))});
    document.add_wire(Wire{Point2(0, 0), Point2(20, 0)}, {});
    EXPECT_TRUE(run_erc(document).empty());
}

TEST(ErcTest, DetectsDuplicateAndMissingReferences)
{
    Document document;
    document.add_component(make_component("R1"), {});
    document.add_component(make_component("R1"), {});
    document.add_component(make_component(""), {});

    const auto violations = run_erc(document);
    ASSERT_EQ(violations.size(), 2);
    // Error 排在 Warning 前。
    EXPECT_EQ(violations[0].rule, "duplicate_reference");
    EXPECT_EQ(violations[0].severity, ErcSeverity::Error);
    EXPECT_EQ(violations[0].objects.size(), 2);
    EXPECT_EQ(violations[1].rule, "missing_reference");
    EXPECT_EQ(violations[1].severity, ErcSeverity::Warning);
}

TEST(ErcTest, DetectsUnconnectedPin)
{
    Document document;
    document.add_component(make_component("R1"), {make_pin(Point2(5, 5))});

    const auto violations = run_erc(document);
    ASSERT_EQ(violations.size(), 1);
    EXPECT_EQ(violations[0].rule, "unconnected_pin");
    EXPECT_EQ(violations[0].severity, ErcSeverity::Warning);
    EXPECT_NE(violations[0].message.find("R1.1"), std::string::npos);
}

TEST(ErcTest, DetectsMultipleOutputDriversOnOneNet)
{
    Document document;
    document.add_component(make_component("U1"), {make_pin(Point2(0, 0))});
    document.add_component(make_component("U2"), {make_pin(Point2(10, 0))});
    document.add_wire(Wire{Point2(0, 0), Point2(10, 0)}, {});

    Port first;
    first.position = Point2(0, 0);
    first.name = "OUT";
    first.direction = PortDirection::Output;
    Port second = first;
    second.position = Point2(10, 0);
    document.add(Entity{first});
    const ObjectId second_id = document.add(Entity{second}).added.front();

    auto violations = run_erc(document);
    ASSERT_EQ(violations.size(), 1);
    EXPECT_EQ(violations[0].rule, "multiple_drivers");
    EXPECT_EQ(violations[0].severity, ErcSeverity::Error);
    EXPECT_EQ(violations[0].objects.size(), 2);

    // 任一输出改为输入后，冲突消失；双向与无源也不作为输出驱动源。
    Object changed = *document.find(second_id);
    std::get<Port>(changed.entity).direction = PortDirection::Input;
    document.update(changed);
    violations = run_erc(document);
    EXPECT_TRUE(violations.empty());
}

TEST(ErcTest, OutputPinAndOutputPortAlsoConflict)
{
    Document document;
    Pin output = make_pin(Point2(0, 0));
    output.electrical_type = PinElectricalType::Output;
    document.add_component(make_component("U1"), {output});
    document.add_wire(Wire{Point2(0, 0), Point2(5, 0)}, {});
    Port port;
    port.position = Point2(5, 0);
    port.name = "OUT";
    port.direction = PortDirection::Output;
    document.add(Entity{port});

    const auto violations = run_erc(document);
    ASSERT_EQ(violations.size(), 1);
    EXPECT_EQ(violations.front().rule, "multiple_drivers");
}

TEST(ErcTest, ReportsBusEntryErrorsAsErrors)
{
    Document document;
    Bus bus;
    bus.start = Point2(0, 0);
    bus.end = Point2(10, 0);
    bus.name = "A[1:0]";
    document.add(Entity{bus});
    document.add_wire(Wire{Point2(0, 5), Point2(10, 5)}, {});
    NetLabel label;
    label.position = Point2(10, 5);
    label.text = "B0";
    document.add(Entity{label});
    document.add(Entity{BusEntry{Point2(5, 0), Point2(5, 5)}});

    const auto violations = run_erc(document);
    ASSERT_EQ(violations.size(), 1);
    EXPECT_EQ(violations.front().rule, "bus_entry");
    EXPECT_EQ(violations.front().severity, ErcSeverity::Error);
    EXPECT_NE(violations.front().message.find("not a member"), std::string::npos);
}

TEST(ErcTest, ReportsLabelConflictsAsErrors)
{
    Document document;
    document.add_component(make_component("R1"), {make_pin(Point2(0, 0))});
    document.add_wire(Wire{Point2(0, 0), Point2(10, 0)}, {});
    NetLabel first;
    first.position = Point2(0, 0);
    first.text = "VCC";
    NetLabel second;
    second.position = Point2(10, 0);
    second.text = "GND";
    document.add(Entity{first});
    document.add(Entity{second});

    const auto violations = run_erc(document);
    // 引脚经导线连接到另一节点，不算未连接；但同一网络出现两个标签名。
    ASSERT_EQ(violations.size(), 1);
    EXPECT_EQ(violations[0].rule, "label_conflict");
    EXPECT_EQ(violations[0].severity, ErcSeverity::Error);
}

TEST(ErcTest, NoConnectSuppressesUnconnectedPin)
{
    Document document;
    document.add_component(make_component("R1"), {make_pin(Point2(5, 5))});
    NoConnect no_connect;
    no_connect.position = Point2(5, 5);
    document.add(Entity{no_connect});

    EXPECT_TRUE(run_erc(document).empty());
}

TEST(ErcTest, DetectsInputPinWithoutDriver)
{
    Document document;
    Pin input = make_pin(Point2(0, 0));
    input.electrical_type = PinElectricalType::Input;
    document.add_component(make_component("U1"), {input});
    document.add_component(make_component("R1"), {make_pin(Point2(10, 0), "1")});
    document.add_wire(Wire{Point2(0, 0), Point2(10, 0)}, {});

    const auto violations = run_erc(document);
    ASSERT_EQ(violations.size(), 1);
    EXPECT_EQ(violations.front().rule, "input_not_driven");
    EXPECT_EQ(violations.front().severity, ErcSeverity::Warning);
    EXPECT_EQ(violations.front().objects.size(), 1);
}

TEST(ErcTest, InputPinDrivenByOutputHasNoViolation)
{
    Document document;
    Pin input = make_pin(Point2(0, 0));
    input.electrical_type = PinElectricalType::Input;
    Pin output = make_pin(Point2(10, 0), "1");
    output.electrical_type = PinElectricalType::Output;
    document.add_component(make_component("U1"), {input});
    document.add_component(make_component("U2"), {output});
    document.add_wire(Wire{Point2(0, 0), Point2(10, 0)}, {});

    EXPECT_TRUE(run_erc(document).empty());
}

TEST(ErcTest, DetectsPowerNetWithoutDriver)
{
    Document document;
    Pin power = make_pin(Point2(0, 0));
    power.electrical_type = PinElectricalType::Power;
    document.add_component(make_component("U1"), {power});
    document.add_component(make_component("R1"), {make_pin(Point2(10, 0), "1")});
    document.add_wire(Wire{Point2(0, 0), Point2(10, 0)}, {});

    const auto violations = run_erc(document);
    ASSERT_EQ(violations.size(), 1);
    EXPECT_EQ(violations.front().rule, "power_not_driven");
    EXPECT_EQ(violations.front().severity, ErcSeverity::Warning);
    EXPECT_EQ(violations.front().objects.size(), 1);
}

TEST(ErcTest, DetectsFloatingWires)
{
    Document document;
    document.add(Wire{Point2(0, 0), Point2(10, 0)});

    const auto violations = run_erc(document);
    ASSERT_EQ(violations.size(), 2);
    // 同一规则集内按规则名排序：dangling_wire 在 net_without_pin 之前。
    EXPECT_EQ(violations[0].rule, "dangling_wire");
    EXPECT_EQ(violations[1].rule, "net_without_pin");
}

