#include <gtest/gtest.h>

#include "core/connectivity.h"
#include "core/io/schematic_json.h"

#include <string>

using namespace eda::core;

namespace {

Document make_electrical_document() {
    Document document;

    Component component;
    component.position = Point2(1.0, 2.0);
    component.rotation = 90.0;
    component.mirrored = true;
    component.reference = "R1";
    component.value = "10k";
    component.footprint = "0603";
    component.manufacturer_part_number = "RC0603-10K";
    component.set_shapes({
        Rectangle{Point2(-2.0, -1.0), Vector2(4.0, 2.0)},
        Line{Point2(-1.0, 0.0), Point2(1.0, 0.0)},
    });
    const ObjectId component_id = document.add(component).added.front();

    Pin pin1;
    pin1.parent_id = component_id;
    pin1.position = Point2(1.0, 3.0);
    pin1.number = "1";
    pin1.name = "A";
    pin1.electrical_type = PinElectricalType::Bidirectional;
    pin1.orientation = PinOrientation::Up;
    pin1.length = 2.5;
    document.add(pin1);

    Pin pin2;
    pin2.parent_id = component_id;
    pin2.position = Point2(1.0, 1.0);
    pin2.number = "2";
    pin2.name = "B";
    pin2.electrical_type = PinElectricalType::Passive;
    pin2.orientation = PinOrientation::Down;
    pin2.length = 2.5;
    document.add(pin2);

    document.add(Wire{Point2(1.0, 3.0), Point2(6.0, 2.0)});
    document.add(Wire{Point2(6.0, 2.0), Point2(1.0, 1.0)});
    document.add(Junction{Point2(6.0, 2.0)});
    document.add(NetLabel{Point2(6.0, 2.0), "VCC", 45.0});

    return document;
}

void expect_same_netlist(const Netlist& lhs, const Netlist& rhs) {
    ASSERT_EQ(lhs.nets.size(), rhs.nets.size());
    for (std::size_t index = 0; index < lhs.nets.size(); ++index) {
        EXPECT_EQ(lhs.nets[index].name, rhs.nets[index].name);
        EXPECT_EQ(lhs.nets[index].pins, rhs.nets[index].pins);
        EXPECT_EQ(lhs.nets[index].wires, rhs.nets[index].wires);
        EXPECT_EQ(lhs.nets[index].junctions, rhs.nets[index].junctions);
        EXPECT_EQ(lhs.nets[index].labels, rhs.nets[index].labels);
    }
    EXPECT_EQ(lhs.label_conflicts, rhs.label_conflicts);
}

} // namespace

TEST(SchematicJsonV2Test, RoundTripKeepsAllElectricalEntities) {
    const Document document = make_electrical_document();
    ASSERT_EQ(document.size(), 7);

    const std::string text = to_json(document);
    const Document reparsed = from_json(text);

    EXPECT_EQ(reparsed.size(), document.size());
    EXPECT_EQ(reparsed.next_id().value, document.next_id().value);
    EXPECT_TRUE(reparsed.objects() == document.objects());

    expect_same_netlist(derive_netlist(document), derive_netlist(reparsed));

    // 逐字段校验 Component 与 Pin，避免默认比较器掩盖差异。
    const auto& original_objects = document.objects();
    for (const auto& [id, object] : original_objects) {
        const Object* copy = reparsed.find(id);
        ASSERT_NE(copy, nullptr);
        if (const Component* component = std::get_if<Component>(&object.entity)) {
            const Component* restored = std::get_if<Component>(&copy->entity);
            ASSERT_NE(restored, nullptr);
            EXPECT_EQ(restored->reference, component->reference);
            EXPECT_EQ(restored->footprint, component->footprint);
            EXPECT_DOUBLE_EQ(restored->rotation, component->rotation);
            EXPECT_EQ(restored->mirrored, component->mirrored);
            EXPECT_EQ(restored->body_shapes().size(), component->body_shapes().size());
        } else if (const Pin* pin = std::get_if<Pin>(&object.entity)) {
            const Pin* restored = std::get_if<Pin>(&copy->entity);
            ASSERT_NE(restored, nullptr);
            EXPECT_EQ(restored->parent_id, pin->parent_id);
            EXPECT_EQ(restored->electrical_type, pin->electrical_type);
            EXPECT_EQ(restored->orientation, pin->orientation);
        }
    }
}

TEST(SchematicJsonV2Test, VersionOneIsRejectedAndCurrentDocumentPreserved) {
    Document document = make_electrical_document();
    const std::size_t size = document.size();
    const std::uint64_t revision = document.revision();
    const ObjectId next_id = document.next_id();

    const std::string v1 = R"({"format": "simpleeda-schematic", "format_version": 1,
        "next_id": 1, "objects": []})";
    EXPECT_THROW(load_from_json(document, v1), SchematicJsonError);

    EXPECT_EQ(document.size(), size);
    EXPECT_EQ(document.revision(), revision);
    EXPECT_EQ(document.next_id(), next_id);
}

TEST(SchematicJsonV2Test, StrayPinInJsonIsRejected) {
    const std::string text = R"({"format": "simpleeda-schematic", "format_version": 2,
        "next_id": 3, "objects": [
        {"id": 1, "type": "pin", "style": {"stroke_color": 1, "fill_color": 0, "line_width": 0.1},
         "visible": true, "locked": false, "parent_id": 2, "position": {"x": 0, "y": 0},
         "number": "1", "name": "", "electrical_type": "passive",
         "orientation": "right", "length": 2.5}]})";
    EXPECT_THROW((void)from_json(text), SchematicJsonError);
}

TEST(SchematicJsonV2Test, RoundTripKeepsNoConnect)
{
    Document document;
    NoConnect no_connect;
    no_connect.position = Point2(3.5, 4.5);
    document.add(no_connect);

    const Document reparsed = from_json(to_json(document));
    ASSERT_EQ(reparsed.size(), 1u);
    const auto& objects = reparsed.objects();
    const auto* restored = std::get_if<NoConnect>(&objects.begin()->second.entity);
    ASSERT_NE(restored, nullptr);
    EXPECT_EQ(restored->position.x(), 3.5);
    EXPECT_EQ(restored->position.y(), 4.5);
    EXPECT_EQ(type_name(type_of(objects.begin()->second)), "no_connect");
}
