#include <gtest/gtest.h>

#include "core/connectivity.h"
#include "core/io/schematic_json.h"

using namespace eda::core;

namespace {

Pin make_pin(const Point2& position)
{
    Pin pin;
    pin.position = position;
    pin.number = "1";
    return pin;
}

Component make_component(const std::string& reference)
{
    Component component;
    component.reference = reference;
    return component;
}

} // namespace

TEST(EntityExtensionsTest, TextPortBusGeometryAndValidity)
{
    Text text;
    text.position = Point2(0, 0);
    text.text = "Hi";
    text.height = 2.5;
    EXPECT_TRUE(is_valid(Entity{text}));
    // 估算文字框：宽 0.6 × 字高 × 字符数，高为字高。
    const Rect2 box = bounds(Entity{text});
    EXPECT_TRUE(box.contains(Point2(0, 0)));
    EXPECT_TRUE(box.contains(Point2(0.6 * 2.5 * 2 - 0.01, 2.4)));

    Text empty = text;
    empty.text.clear();
    EXPECT_FALSE(is_valid(Entity{empty}));
    Text zero_height = text;
    zero_height.height = 0.0;
    EXPECT_FALSE(is_valid(Entity{zero_height}));

    Port port;
    port.position = Point2(3, 4);
    port.name = "VCC";
    EXPECT_TRUE(is_valid(Entity{port}));
    Port unnamed = port;
    unnamed.name.clear();
    EXPECT_FALSE(is_valid(Entity{unnamed}));

    Bus bus;
    bus.start = Point2(0, 0);
    bus.end = Point2(10, 0);
    bus.name = "A[3:0]";
    EXPECT_TRUE(is_valid(Entity{bus}));

    // 平移与命中。
    const Entity moved_text = translated(Entity{text}, Vector2(5, 5));
    EXPECT_TRUE(std::get<Text>(moved_text).position.isApprox(Point2(5, 5), 1e-9));
    const Entity moved_bus = translated(Entity{bus}, Vector2(1, 2));
    EXPECT_TRUE(std::get<Bus>(moved_bus).start.isApprox(Point2(1, 2), 1e-9));
    EXPECT_TRUE(std::get<Bus>(moved_bus).end.isApprox(Point2(11, 2), 1e-9));

    Object bus_object{ObjectId{1}, Entity{bus}, Style{}, true, false};
    EXPECT_TRUE(hit_test(bus_object, Point2(5, 0.1), 0.2));
    EXPECT_FALSE(hit_test(bus_object, Point2(5, 3), 0.2));
    Object text_object{ObjectId{2}, Entity{text}, Style{}, true, false};
    EXPECT_TRUE(hit_test(text_object, Point2(1, 1), 0.0));
    EXPECT_FALSE(hit_test(text_object, Point2(-5, -5), 0.0));
}

TEST(EntityExtensionsTest, JsonRoundTripKeepsTextPortBus)
{
    Document document;
    Text text;
    text.position = Point2(1.5, -2.0);
    text.text = "注释 Note";
    text.rotation = 90.0;
    text.height = 3.5;
    document.add(Entity{text});

    Port port;
    port.position = Point2(4, 5);
    port.name = "VCC";
    port.rotation = 180.0;
    document.add(Entity{port});

    Bus bus;
    bus.start = Point2(0, 0);
    bus.end = Point2(20, 0);
    bus.name = "D[0:7]";
    document.add(Entity{bus});

    const Document restored = from_json(to_json(document));
    ASSERT_EQ(restored.size(), 3);
    EXPECT_EQ(restored.next_id(), document.next_id());
    EXPECT_EQ(restored.objects(), document.objects());
}

TEST(EntityExtensionsTest, ExpandBusNameParsesRangesAndRejectsInvalid)
{
    const auto descending = expand_bus_name("A[7:0]");
    ASSERT_EQ(descending.size(), 8);
    EXPECT_EQ(descending.front(), "A7");
    EXPECT_EQ(descending.back(), "A0");

    const auto ascending = expand_bus_name("D[0:3]");
    EXPECT_EQ(ascending, std::vector<std::string>({"D0", "D1", "D2", "D3"}));

    // 尾部空白允许；其余非法形式一律返回空。
    EXPECT_EQ(expand_bus_name("A[1:0] ").size(), 2);
    EXPECT_TRUE(expand_bus_name("VCC").empty());
    EXPECT_TRUE(expand_bus_name("A[0:99]").empty()); // 超过 64 成员上限
    EXPECT_TRUE(expand_bus_name("[7:0]").empty());
    EXPECT_TRUE(expand_bus_name("A[7]").empty());
    EXPECT_TRUE(expand_bus_name("A[x:0]").empty());
    EXPECT_TRUE(expand_bus_name("").empty());
}

TEST(EntityExtensionsTest, PortNamesNetAndTakesPrecedenceOverLabel)
{
    Document document;
    document.add_component(make_component("R1"), {make_pin(Point2(0, 0))});
    document.add_component(make_component("R2"), {make_pin(Point2(10, 0))});
    document.add_wire(Wire{Point2(0, 0), Point2(10, 0)}, {});
    Port port;
    port.position = Point2(0, 0);
    port.name = "VCC";
    document.add(Entity{port});

    Netlist netlist = derive_netlist(document);
    ASSERT_EQ(netlist.nets.size(), 1);
    EXPECT_EQ(netlist.nets.front().name, "VCC");
    EXPECT_EQ(netlist.nets.front().ports.size(), 1);
    EXPECT_TRUE(netlist.label_conflicts.empty());

    // 同一网络再挂一个不同名标签：端口名仍优先，但报告命名冲突。
    NetLabel label;
    label.position = Point2(10, 0);
    label.text = "NET_A";
    document.add(Entity{label});
    netlist = derive_netlist(document);
    ASSERT_EQ(netlist.nets.size(), 1);
    EXPECT_EQ(netlist.nets.front().name, "VCC");
    ASSERT_EQ(netlist.label_conflicts.size(), 1);
}

TEST(EntityExtensionsTest, BusDoesNotShortNetsAndExpandsMembers)
{
    Document document;
    document.add_component(make_component("R1"), {make_pin(Point2(0, 0))});
    document.add_component(make_component("R2"), {make_pin(Point2(10, 0))});
    Bus bus;
    bus.start = Point2(0, 0);
    bus.end = Point2(10, 0);
    bus.name = "A[3:0]";
    document.add(Entity{bus});

    const Netlist netlist = derive_netlist(document);
    // 两个孤立引脚仍是两个独立网络：总线不短接任何网络。
    EXPECT_EQ(netlist.nets.size(), 2);
    ASSERT_EQ(netlist.buses.size(), 1);
    EXPECT_EQ(netlist.buses.front().name, "A[3:0]");
    EXPECT_EQ(netlist.buses.front().members,
              std::vector<std::string>({"A3", "A2", "A1", "A0"}));
}
