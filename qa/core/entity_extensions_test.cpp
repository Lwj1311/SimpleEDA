#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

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

    BusEntry entry;
    entry.start = Point2(5, 0);
    entry.end = Point2(8, 3);
    EXPECT_TRUE(is_valid(Entity{entry}));
    EXPECT_EQ(type_name(type_of(Entity{entry})), "bus_entry");

    // 平移与命中。
    const Entity moved_text = translated(Entity{text}, Vector2(5, 5));
    EXPECT_TRUE(std::get<Text>(moved_text).position.isApprox(Point2(5, 5), 1e-9));
    const Entity moved_bus = translated(Entity{bus}, Vector2(1, 2));
    EXPECT_TRUE(std::get<Bus>(moved_bus).start.isApprox(Point2(1, 2), 1e-9));
    EXPECT_TRUE(std::get<Bus>(moved_bus).end.isApprox(Point2(11, 2), 1e-9));
    const Entity moved_entry = translated(Entity{entry}, Vector2(1, 2));
    EXPECT_TRUE(std::get<BusEntry>(moved_entry).start.isApprox(Point2(6, 2), 1e-9));
    EXPECT_TRUE(std::get<BusEntry>(moved_entry).end.isApprox(Point2(9, 5), 1e-9));

    Object bus_object{ObjectId{1}, Entity{bus}, Style{}, true, false};
    EXPECT_TRUE(hit_test(bus_object, Point2(5, 0.1), 0.2));
    EXPECT_FALSE(hit_test(bus_object, Point2(5, 3), 0.2));
    Object text_object{ObjectId{2}, Entity{text}, Style{}, true, false};
    EXPECT_TRUE(hit_test(text_object, Point2(1, 1), 0.0));
    EXPECT_FALSE(hit_test(text_object, Point2(-5, -5), 0.0));

    Text multiline = text;
    multiline.text = "A\nBBB";
    multiline.height = 2.0;
    multiline.alignment = TextAlignment::Center;
    const Rect2 centered = bounds(Entity{multiline});
    EXPECT_NEAR(centered.min().x(), -1.8, 1e-9);
    EXPECT_NEAR(centered.max().x(), 1.8, 1e-9);
    EXPECT_NEAR(centered.min().y(), -2.4, 1e-9);
    EXPECT_NEAR(centered.max().y(), 2.0, 1e-9);

    multiline.alignment = TextAlignment::Right;
    const Rect2 right = bounds(Entity{multiline});
    EXPECT_NEAR(right.min().x(), -3.6, 1e-9);
    EXPECT_NEAR(right.max().x(), 0.0, 1e-9);
}

TEST(EntityExtensionsTest, JsonRoundTripKeepsTextPortBus)
{
    Document document;
    Text text;
    text.position = Point2(1.5, -2.0);
    text.text = "第一行\nSecond line";
    text.rotation = 90.0;
    text.height = 3.5;
    text.alignment = TextAlignment::Center;
    text.bold = true;
    text.italic = true;
    Style text_style;
    text_style.stroke_color = 0xff336699;
    const ObjectId text_id = document.add(Entity{text}, text_style).added.front();
    Object text_object = *document.find(text_id);
    text_object.z_order = -7;
    document.update(text_object);

    Port port;
    port.position = Point2(4, 5);
    port.name = "VCC";
    port.rotation = 180.0;
    port.direction = PortDirection::Output;
    document.add(Entity{port});

    Bus bus;
    bus.start = Point2(0, 0);
    bus.end = Point2(20, 0);
    bus.name = "D[0:7]";
    document.add(Entity{bus});

    BusEntry entry;
    entry.start = Point2(10, 0);
    entry.end = Point2(13, 3);
    document.add(Entity{entry});

    const Document restored = from_json(to_json(document));
    ASSERT_EQ(restored.size(), 4);
    EXPECT_EQ(restored.next_id(), document.next_id());
    EXPECT_EQ(restored.objects(), document.objects());
}

TEST(EntityExtensionsTest, LegacyJsonDefaultsNewPortAndTextProperties)
{
    Document document;
    Port port;
    port.name = "LEGACY";
    const ObjectId port_id = document.add(Entity{port}).added.front();
    Text text;
    text.text = "old";
    const ObjectId text_id = document.add(Entity{text}).added.front();

    nlohmann::json root = nlohmann::json::parse(to_json(document));
    for (auto& object : root["objects"]) {
        object.erase("direction");
        object.erase("alignment");
        object.erase("bold");
        object.erase("italic");
        object.erase("z_order");
    }
    const Document restored = from_json(root.dump());
    const auto& restored_port = std::get<Port>(restored.find(port_id)->entity);
    const auto& restored_text = std::get<Text>(restored.find(text_id)->entity);
    EXPECT_EQ(restored_port.direction, PortDirection::Passive);
    EXPECT_EQ(restored_text.alignment, TextAlignment::Left);
    EXPECT_FALSE(restored_text.bold);
    EXPECT_FALSE(restored_text.italic);
    EXPECT_EQ(restored.find(port_id)->z_order, 0);
    EXPECT_EQ(restored.find(text_id)->z_order, 0);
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

TEST(EntityExtensionsTest, BusEntryConnectsMidWireWithoutShortingBusSide)
{
    Document document;
    document.add_component(make_component("R1"), {make_pin(Point2(5, 0))});
    Bus bus;
    bus.start = Point2(0, 0);
    bus.end = Point2(10, 0);
    bus.name = "A[1:0]";
    document.add(Entity{bus});
    document.add_wire(Wire{Point2(0, 5), Point2(10, 5)}, {});
    NetLabel label;
    label.position = Point2(10, 5);
    label.text = "A1";
    document.add(Entity{label});
    const ObjectId entry_id = document.add(Entity{BusEntry{Point2(5, 0), Point2(5, 5)}})
                                  .added.front();

    const Netlist netlist = derive_netlist(document);
    ASSERT_EQ(netlist.nets.size(), 2);
    const Net* member_net = nullptr;
    for (const Net& net : netlist.nets) {
        if (net.name == "A1") {
            member_net = &net;
        }
    }
    ASSERT_NE(member_net, nullptr);
    EXPECT_EQ(member_net->wires.size(), 1);
    EXPECT_EQ(member_net->bus_entries, std::vector<ObjectId>({entry_id}));
    // 总线侧的孤立 Pin 不能被入口短接到 A1。
    EXPECT_TRUE(member_net->pins.empty());
    ASSERT_EQ(netlist.buses.size(), 1);
    EXPECT_EQ(netlist.buses.front().entries, std::vector<ObjectId>({entry_id}));
    EXPECT_EQ(netlist.buses.front().connected_members, std::vector<std::string>({"A1"}));
    EXPECT_TRUE(netlist.bus_errors.empty());
}

TEST(EntityExtensionsTest, BusEntryReportsTopologyAndMemberErrors)
{
    Document document;
    Bus bus;
    bus.start = Point2(0, 0);
    bus.end = Point2(10, 0);
    bus.name = "A[1:0]";
    document.add(Entity{bus});
    document.add_wire(Wire{Point2(0, 5), Point2(10, 5)}, {});
    NetLabel wrong_label;
    wrong_label.position = Point2(10, 5);
    wrong_label.text = "B0";
    document.add(Entity{wrong_label});
    document.add(Entity{BusEntry{Point2(5, 0), Point2(5, 5)}});   // 非成员网络
    document.add(Entity{BusEntry{Point2(20, 0), Point2(5, 5)}});  // 起点不在总线上
    document.add(Entity{BusEntry{Point2(7, 0), Point2(20, 20)}}); // 导线侧无网络

    Netlist netlist = derive_netlist(document);
    EXPECT_EQ(netlist.bus_errors.size(), 3);
    ASSERT_EQ(netlist.buses.size(), 1);
    EXPECT_EQ(netlist.buses.front().entries.size(), 2);
    EXPECT_TRUE(netlist.buses.front().connected_members.empty());

    Document ambiguous;
    Bus first = bus;
    Bus second = bus;
    ambiguous.add(Entity{first});
    ambiguous.add(Entity{second});
    ambiguous.add(Entity{BusEntry{Point2(5, 0), Point2(5, 5)}});
    netlist = derive_netlist(ambiguous);
    ASSERT_EQ(netlist.bus_errors.size(), 1);
    EXPECT_NE(netlist.bus_errors.front().find("more than one bus"), std::string::npos);

    Document unnamed;
    bus.name.clear();
    unnamed.add(Entity{bus});
    unnamed.add_wire(Wire{Point2(0, 5), Point2(10, 5)}, {});
    unnamed.add(Entity{BusEntry{Point2(5, 0), Point2(5, 5)}});
    netlist = derive_netlist(unnamed);
    ASSERT_EQ(netlist.bus_errors.size(), 1);
    EXPECT_NE(netlist.bus_errors.front().find("no valid members"), std::string::npos);
}

TEST(EntityExtensionsTest, BusEntryUsesRangesFromLabelsAndPortsOnBus)
{
    Document document;
    Bus first{Point2(0, 0), Point2(10, 0), {}};
    document.add(Entity{first});
    NetLabel bus_label;
    bus_label.position = Point2(5, 0);
    bus_label.text = "A[1:0]";
    document.add(Entity{bus_label});
    document.add_wire(Wire{Point2(0, 5), Point2(10, 5)}, {});
    NetLabel member_label;
    member_label.position = Point2(10, 5);
    member_label.text = "A0";
    document.add(Entity{member_label});
    document.add(Entity{BusEntry{Point2(5, 0), Point2(5, 5)}});

    Bus second{Point2(20, 0), Point2(30, 0), {}};
    document.add(Entity{second});
    Port bus_port;
    bus_port.position = Point2(25, 0);
    bus_port.name = "D[0:1]";
    document.add(Entity{bus_port});
    document.add_wire(Wire{Point2(20, 5), Point2(30, 5)}, {});
    NetLabel second_member;
    second_member.position = Point2(30, 5);
    second_member.text = "D1";
    document.add(Entity{second_member});
    document.add(Entity{BusEntry{Point2(25, 0), Point2(25, 5)}});

    const Netlist netlist = derive_netlist(document);
    ASSERT_EQ(netlist.buses.size(), 2);
    EXPECT_EQ(netlist.buses[0].members, std::vector<std::string>({"A1", "A0"}));
    EXPECT_EQ(netlist.buses[0].connected_members, std::vector<std::string>({"A0"}));
    EXPECT_EQ(netlist.buses[1].members, std::vector<std::string>({"D0", "D1"}));
    EXPECT_EQ(netlist.buses[1].connected_members, std::vector<std::string>({"D1"}));
    EXPECT_TRUE(netlist.bus_errors.empty());
}
