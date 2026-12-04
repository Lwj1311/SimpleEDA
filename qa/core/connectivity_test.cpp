#include <gtest/gtest.h>

#include "core/connectivity.h"
#include "core/document.h"

#include <algorithm>
#include <string>

using namespace eda::core;

namespace {

Component make_component() {
    Component component;
    component.reference = "U1";
    component.body.push_back(Rectangle{Point2(-2.0, -2.0), Vector2(4.0, 4.0)});
    return component;
}

ObjectId add_pin(Document& document, ObjectId parent, const Point2& position,
                 const std::string& number) {
    Pin pin;
    pin.parent_id = parent;
    pin.position = position;
    pin.number = number;
    return document.add(pin).added.front();
}

ObjectId add_wire(Document& document, const Point2& start, const Point2& end) {
    return document.add(Wire{start, end}).added.front();
}

bool contains(const std::vector<ObjectId>& ids, ObjectId id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

} // namespace

TEST(ConnectivityTest, SeriesWiresAndJunctionFormSingleNet) {
    Document document;
    const ObjectId component = document.add(make_component()).added.front();
    const ObjectId pin1 = add_pin(document, component, Point2(0, 1), "1");
    const ObjectId pin2 = add_pin(document, component, Point2(0, -1), "2");

    const ObjectId wire1 = add_wire(document, Point2(0, 1), Point2(5, 0));
    const ObjectId wire2 = add_wire(document, Point2(5, 0), Point2(0, -1));
    document.add(Junction{Point2(5, 0)});

    const Netlist netlist = derive_netlist(document);
    ASSERT_EQ(netlist.nets.size(), 1);
    const Net& net = netlist.nets.front();
    EXPECT_EQ(net.name, "net_1");
    ASSERT_EQ(net.pins.size(), 2);
    EXPECT_TRUE(contains(net.pins, pin1));
    EXPECT_TRUE(contains(net.pins, pin2));
    ASSERT_EQ(net.wires.size(), 2);
    EXPECT_TRUE(contains(net.wires, wire1));
    EXPECT_TRUE(contains(net.wires, wire2));
    EXPECT_TRUE(netlist.label_conflicts.empty());
}

TEST(ConnectivityTest, NetLabelNamesTheNet) {
    Document document;
    const ObjectId component = document.add(make_component()).added.front();
    add_pin(document, component, Point2(0, 1), "1");
    add_pin(document, component, Point2(0, -1), "2");
    add_wire(document, Point2(0, 1), Point2(5, 0));
    add_wire(document, Point2(5, 0), Point2(0, -1));
    document.add(Junction{Point2(5, 0)});
    document.add(NetLabel{Point2(5, 0), "VCC", 0.0});

    const Netlist netlist = derive_netlist(document);
    ASSERT_EQ(netlist.nets.size(), 1);
    EXPECT_EQ(netlist.nets.front().name, "VCC");
}

TEST(ConnectivityTest, DisconnectedGroupsProduceSeparateNets) {
    Document document;
    const ObjectId component_a = document.add(make_component()).added.front();
    const ObjectId pin_a1 = add_pin(document, component_a, Point2(0, 1), "1");
    const ObjectId pin_a2 = add_pin(document, component_a, Point2(0, -1), "2");
    add_wire(document, Point2(0, 1), Point2(0, -1));

    const ObjectId component_b = document.add(make_component()).added.front();
    const ObjectId pin_b1 = add_pin(document, component_b, Point2(20, 1), "1");
    const ObjectId pin_b2 = add_pin(document, component_b, Point2(20, -1), "2");
    add_wire(document, Point2(20, 1), Point2(20, -1));

    const Netlist netlist = derive_netlist(document);
    ASSERT_EQ(netlist.nets.size(), 2);

    const Net& first = netlist.nets[0];
    const Net& second = netlist.nets[1];
    EXPECT_TRUE(contains(first.pins, pin_a1));
    EXPECT_TRUE(contains(first.pins, pin_a2));
    EXPECT_FALSE(contains(first.pins, pin_b1));
    EXPECT_TRUE(contains(second.pins, pin_b1));
    EXPECT_TRUE(contains(second.pins, pin_b2));
    EXPECT_FALSE(contains(second.pins, pin_a1));
}

TEST(ConnectivityTest, CoincidentWireEndpointsConnectWithoutJunction) {
    Document document;
    add_wire(document, Point2(0, 0), Point2(5, 0));
    add_wire(document, Point2(5, 0), Point2(10, 0));

    const Netlist netlist = derive_netlist(document);
    ASSERT_EQ(netlist.nets.size(), 1);
    EXPECT_EQ(netlist.nets.front().wires.size(), 2);
}

TEST(ConnectivityTest, ConflictingLabelsAreReportedWithoutThrowing) {
    Document document;
    const ObjectId component = document.add(make_component()).added.front();
    add_pin(document, component, Point2(0, 1), "1");
    add_pin(document, component, Point2(0, -1), "2");
    add_wire(document, Point2(0, 1), Point2(5, 0));
    add_wire(document, Point2(5, 0), Point2(0, -1));
    document.add(NetLabel{Point2(5, 0), "VCC", 0.0});
    document.add(NetLabel{Point2(0, 1), "GND", 0.0});

    const Netlist netlist = derive_netlist(document);
    ASSERT_EQ(netlist.nets.size(), 1);
    EXPECT_FALSE(netlist.label_conflicts.empty());
}
