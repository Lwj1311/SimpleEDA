#include <gtest/gtest.h>

#include "core/commands.h"
#include "core/document.h"

#include <cmath>
#include <limits>
#include <string>
#include <vector>

using namespace eda::core;

namespace {

Component make_resistor(const Point2& position, const std::string& reference = "R1")
{
    Component component;
    component.position = position;
    component.reference = reference;
    component.value = "10k";
    component.body = {Rectangle{Point2(-2.54, -1.27), Vector2(5.08, 2.54)}};
    return component;
}

std::vector<Pin> resistor_pins(const Point2& origin = Point2::Zero())
{
    Pin first;
    first.number = "1";
    first.position = origin + Vector2(-5.08, 0.0);
    first.electrical_type = PinElectricalType::Passive;
    first.orientation = PinOrientation::Right;
    first.length = 2.54;

    Pin second = first;
    second.number = "2";
    second.position = origin + Vector2(5.08, 0.0);
    second.orientation = PinOrientation::Left;
    return {first, second};
}

Point2 pin_position(const Document& document, ObjectId id)
{
    return std::get<Pin>(document.find(id)->entity).position;
}

PinOrientation pin_orientation(const Document& document, ObjectId id)
{
    return std::get<Pin>(document.find(id)->entity).orientation;
}

} // namespace

TEST(DocumentComponentTest, AddComponentIsAtomicAndCascadesPins)
{
    Document document;
    const ChangeSet change = document.add_component(make_resistor(Point2(10.0, 20.0)),
                                                    resistor_pins(Point2(10.0, 20.0)));
    ASSERT_EQ(change.added.size(), 3u);
    EXPECT_EQ(document.size(), 3u);
    EXPECT_EQ(document.revision(), 1u);

    const ObjectId component_id = change.added.front();
    const auto* component = std::get_if<Component>(&document.find(component_id)->entity);
    ASSERT_NE(component, nullptr);
    EXPECT_EQ(component->reference, "R1");

    const auto children = document.children_of(component_id);
    ASSERT_EQ(children.size(), 2u);
    for (const ObjectId pin_id : children) {
        const auto* pin = std::get_if<Pin>(&document.find(pin_id)->entity);
        ASSERT_NE(pin, nullptr);
        EXPECT_EQ(pin->parent_id, component_id);
    }

    EXPECT_EQ(document.next_reference("R"), "R2");

    const ChangeSet removed = document.remove(component_id);
    EXPECT_EQ(removed.removed.size(), 3u);
    EXPECT_TRUE(document.empty());
}

TEST(DocumentComponentTest, NextReferenceScansPrefixAndAvoidsGaps)
{
    Document document;
    document.add_component(make_resistor(Point2(0.0, 0.0), "R1"), {});
    document.add_component(make_resistor(Point2(5.0, 0.0), "R3"), {});
    EXPECT_EQ(document.next_reference("R"), "R4");
    EXPECT_EQ(document.next_reference("C"), "C1");

    document.add_component(make_resistor(Point2(10.0, 0.0), "C1"), {});
    EXPECT_EQ(document.next_reference("C"), "C2");
}

TEST(DocumentComponentTest, InvalidInputRollsBackWithoutRevision)
{
    Document document;
    auto pins = resistor_pins();
    pins[1].position = Point2(std::numeric_limits<double>::quiet_NaN(), 0.0);
    EXPECT_THROW(document.add_component(make_resistor(Point2(0.0, 0.0)), pins),
                 std::invalid_argument);
    EXPECT_TRUE(document.empty());
    EXPECT_EQ(document.revision(), 0u);
    EXPECT_EQ(document.next_id().value, 1u);

    auto broken = make_resistor(Point2(0.0, 0.0));
    broken.body.push_back(Rectangle{Point2(std::numeric_limits<double>::quiet_NaN(), 0.0),
                                    Vector2(1.0, 1.0)});
    EXPECT_THROW(document.add_component(broken, {}), std::invalid_argument);
    EXPECT_TRUE(document.empty());
    EXPECT_EQ(document.revision(), 0u);
}

TEST(DocumentComponentTest, TransformRotatesPinsExactlyAndRollsBackOnInvalidPose)
{
    Document document;
    const ChangeSet change = document.add_component(make_resistor(Point2(10.0, 20.0)),
                                                    resistor_pins(Point2(10.0, 20.0)));
    const ObjectId component_id = change.added.front();
    const auto children = document.children_of(component_id);
    ASSERT_EQ(children.size(), 2u);

    std::vector<Point2> original;
    for (const ObjectId pin_id : children) {
        original.push_back(pin_position(document, pin_id));
    }

    // 90° 逆时针：左引脚在器件正下方，朝向由 Right 变为 Up。
    document.transform_component(component_id, 90.0, false);
    EXPECT_DOUBLE_EQ(pin_position(document, children[0]).x(), 10.0);
    EXPECT_DOUBLE_EQ(pin_position(document, children[0]).y(), 20.0 - 5.08);
    EXPECT_EQ(pin_orientation(document, children[0]), PinOrientation::Up);

    // 再转三次（共 360°）后引脚坐标逐位还原。
    document.transform_component(component_id, 180.0, false);
    document.transform_component(component_id, 270.0, false);
    document.transform_component(component_id, 360.0, false);
    for (std::size_t index = 0; index < children.size(); ++index) {
        EXPECT_NEAR(pin_position(document, children[index]).x(), original[index].x(), 1e-9);
        EXPECT_NEAR(pin_position(document, children[index]).y(), original[index].y(), 1e-9);
    }

    const std::uint64_t revision = document.revision();
    EXPECT_THROW(document.transform_component(component_id,
                                              std::numeric_limits<double>::quiet_NaN(), false),
                 std::invalid_argument);
    EXPECT_EQ(document.revision(), revision);
    EXPECT_DOUBLE_EQ(std::get<Component>(document.find(component_id)->entity).rotation, 360.0);
}

TEST(DocumentComponentTest, MirrorUpdatesPinPositionsAndHistoryRestoresPose)
{
    Document document;
    CommandHistory history;
    const ChangeSet change = history.add_component(document, make_resistor(Point2(10.0, 20.0)),
                                                   resistor_pins(Point2(10.0, 20.0)));
    const ObjectId component_id = change.added.front();
    const auto children = document.children_of(component_id);
    ASSERT_EQ(children.size(), 2u);

    history.transform_component(document, component_id, 0.0, true);
    EXPECT_TRUE(std::get<Component>(document.find(component_id)->entity).mirrored);
    EXPECT_DOUBLE_EQ(pin_position(document, children[0]).x(), 10.0 + 5.08);
    EXPECT_DOUBLE_EQ(pin_position(document, children[1]).x(), 10.0 - 5.08);
    EXPECT_EQ(pin_orientation(document, children[0]), PinOrientation::Left);
    EXPECT_EQ(pin_orientation(document, children[1]), PinOrientation::Right);

    history.undo(document);
    const auto* component = std::get_if<Component>(&document.find(component_id)->entity);
    ASSERT_NE(component, nullptr);
    EXPECT_FALSE(component->mirrored);
    EXPECT_DOUBLE_EQ(pin_position(document, children[0]).x(), 10.0 - 5.08);
    EXPECT_EQ(pin_orientation(document, children[0]), PinOrientation::Right);

    history.undo(document);
    EXPECT_TRUE(document.empty());
    history.redo(document);
    ASSERT_EQ(document.size(), 3u);
    history.redo(document);
    EXPECT_TRUE(std::get<Component>(document.find(component_id)->entity).mirrored);
}
