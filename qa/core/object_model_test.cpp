#include <gtest/gtest.h>

#include "core/commands.h"
#include "core/document.h"
#include "core/object.h"

#include <stdexcept>
#include <vector>

using namespace eda::core;

namespace {

Component make_component(double x = 0.0, double y = 0.0) {
    Component component;
    component.position = Point2(x, y);
    component.reference = "U1";
    component.value = "10k";
    component.footprint = "0603";
    component.set_shapes({Rectangle{Point2(-2.0, -1.0), Vector2(4.0, 2.0)}});
    return component;
}

std::vector<Object> make_one_of_each() {
    std::vector<Object> objects;
    objects.push_back(Object{ObjectId{1}, Line{Point2(0, 0), Point2(4, 0)}, {}, true, false});
    objects.push_back(
        Object{ObjectId{2}, Rectangle{Point2(0, 0), Vector2(2, 3)}, {}, true, false});
    objects.push_back(Object{ObjectId{3}, Point{Point2(1, 1)}, {}, true, false});
    objects.push_back(Object{ObjectId{4}, make_component(), {}, true, false});
    objects.push_back(Object{ObjectId{5}, Pin{ObjectId{4}, Point2(0, 1), "1", "A",
                                                PinElectricalType::Passive,
                                                PinOrientation::Right, 2.5},
                             {}, true, false});
    objects.push_back(Object{ObjectId{6}, Wire{Point2(0, 1), Point2(5, 0)}, {}, true, false});
    objects.push_back(Object{ObjectId{7}, Junction{Point2(5, 0)}, {}, true, false});
    objects.push_back(Object{ObjectId{8}, NetLabel{Point2(5, 0), "VCC", 0.0}, {}, true, false});
    return objects;
}

} // namespace

TEST(ObjectModelTest, AllEntityTypesSupportQueries) {
    const std::vector<Object> objects = make_one_of_each();
    const std::vector<std::string_view> expected_names = {
        "line",   "rectangle", "point",  "component",
        "pin",    "wire",      "junction", "netlabel",
    };

    ASSERT_EQ(objects.size(), expected_names.size());
    for (std::size_t index = 0; index < objects.size(); ++index) {
        Object object = objects[index];
        EXPECT_EQ(type_name(type_of(object)), expected_names[index]);
        EXPECT_TRUE(is_valid(object)) << expected_names[index];

        const Rect2 box = bounds(object);
        EXPECT_TRUE(box.min().allFinite()) << expected_names[index];
        EXPECT_TRUE(box.max().allFinite()) << expected_names[index];

        // 在每个类型包围盒中心做命中测试与求交，不应崩溃。
        const Point2 center = (box.min() + box.max()) * 0.5;
        (void)hit_test(object, center, 0.5);
        (void)intersects(object, box);

        translate(object.entity, Vector2(1.0, 1.0));
        EXPECT_TRUE(is_valid(object)) << expected_names[index];
    }
}

TEST(ObjectModelTest, TranslateMovesWireEndpointsAndComponentOrigin) {
    Entity component_entity = make_component();
    translate(component_entity, Vector2(3.0, 4.0));
    const Component& component = std::get<Component>(component_entity);
    EXPECT_DOUBLE_EQ(component.position.x(), 3.0);
    EXPECT_DOUBLE_EQ(component.position.y(), 4.0);
    // body 为本地坐标，不随平移改变。
    EXPECT_DOUBLE_EQ(std::get<Rectangle>(component.body_shapes().front().shape).position.x(),
                     -2.0);

    Entity wire_entity = Wire{Point2(0, 0), Point2(1, 0)};
    translate(wire_entity, Vector2(2.0, 0.0));
    const Wire& wire = std::get<Wire>(wire_entity);
    EXPECT_DOUBLE_EQ(wire.start.x(), 2.0);
    EXPECT_DOUBLE_EQ(wire.end.x(), 3.0);
}

TEST(ObjectModelTest, RemovingComponentCascadesToItsPins) {
    Document document;
    const ObjectId component =
        document.add(make_component()).added.front();
    const ObjectId pin1 =
        document.add(Pin{component, Point2(1, 0), "1", "", PinElectricalType::Passive,
                         PinOrientation::Right, 2.5}).added.front();
    const ObjectId pin2 =
        document.add(Pin{component, Point2(-1, 0), "2", "", PinElectricalType::Passive,
                         PinOrientation::Left, 2.5}).added.front();
    ASSERT_EQ(document.size(), 3);
    EXPECT_EQ(document.children_of(component).size(), 2);

    const std::uint64_t revision = document.revision();
    const ChangeSet changes = document.remove(component);

    EXPECT_EQ(document.size(), 0);
    EXPECT_EQ(document.revision(), revision + 1);
    EXPECT_EQ(changes.removed.size(), 3);
    EXPECT_EQ(document.find(pin1), nullptr);
    EXPECT_EQ(document.find(pin2), nullptr);
    EXPECT_TRUE(document.children_of(component).empty());
}

TEST(ObjectModelTest, MovingComponentMovesItsPins) {
    Document document;
    const ObjectId component = document.add(make_component()).added.front();
    const ObjectId pin1 =
        document.add(Pin{component, Point2(1, 0), "1", "", PinElectricalType::Passive,
                         PinOrientation::Right, 2.5}).added.front();
    const ObjectId pin2 =
        document.add(Pin{component, Point2(-1, 0), "2", "", PinElectricalType::Passive,
                         PinOrientation::Left, 2.5}).added.front();

    const std::uint64_t revision = document.revision();
    document.move(component, Vector2(10.0, 20.0));

    EXPECT_EQ(document.revision(), revision + 1);
    EXPECT_DOUBLE_EQ(std::get<Component>(document.find(component)->entity).position.x(), 10.0);
    EXPECT_DOUBLE_EQ(std::get<Pin>(document.find(pin1)->entity).position.x(), 11.0);
    EXPECT_DOUBLE_EQ(std::get<Pin>(document.find(pin1)->entity).position.y(), 20.0);
    EXPECT_DOUBLE_EQ(std::get<Pin>(document.find(pin2)->entity).position.x(), 9.0);
}

TEST(ObjectModelTest, StrayPinIsRejectedWithoutMutatingDocument) {
    Document document;
    Pin missing_parent;
    missing_parent.parent_id = ObjectId{999};
    missing_parent.position = Point2(0, 0);
    missing_parent.number = "1";
    EXPECT_THROW((void)document.add(missing_parent), std::invalid_argument);
    EXPECT_EQ(document.size(), 0);

    // 父对象不是 Component 时同样被拒绝。
    const ObjectId point = document.add(Point{Point2(0, 0)}).added.front();
    Pin wrong_parent;
    wrong_parent.parent_id = point;
    wrong_parent.position = Point2(0, 0);
    wrong_parent.number = "1";
    EXPECT_THROW((void)document.add(wrong_parent), std::invalid_argument);
    EXPECT_EQ(document.size(), 1);
}

TEST(ObjectModelTest, UndoRedoComponentMoveKeepsPinsInSync) {
    Document document;
    CommandHistory history;
    const ObjectId component = history.add(document, make_component()).added.front();
    const ObjectId pin1 =
        history.add(document, Pin{component, Point2(1, 0), "1", "",
                                  PinElectricalType::Passive, PinOrientation::Right, 2.5})
            .added.front();

    history.move(document, component, Vector2(5.0, 0.0));
    EXPECT_DOUBLE_EQ(std::get<Pin>(document.find(pin1)->entity).position.x(), 6.0);

    history.undo(document);
    EXPECT_DOUBLE_EQ(std::get<Component>(document.find(component)->entity).position.x(), 0.0);
    EXPECT_DOUBLE_EQ(std::get<Pin>(document.find(pin1)->entity).position.x(), 1.0);

    history.redo(document);
    EXPECT_DOUBLE_EQ(std::get<Pin>(document.find(pin1)->entity).position.x(), 6.0);
}

TEST(ObjectModelTest, UndoComponentDeleteRestoresItsPins) {
    Document document;
    CommandHistory history;
    const ObjectId component = history.add(document, make_component()).added.front();
    const ObjectId pin1 =
        history.add(document, Pin{component, Point2(1, 0), "1", "",
                                  PinElectricalType::Passive, PinOrientation::Right, 2.5})
            .added.front();
    const ObjectId pin2 =
        history.add(document, Pin{component, Point2(-1, 0), "2", "",
                                  PinElectricalType::Passive, PinOrientation::Left, 2.5})
            .added.front();

    history.remove(document, component);
    EXPECT_EQ(document.size(), 0);

    history.undo(document);
    ASSERT_EQ(document.size(), 3);
    ASSERT_NE(document.find(pin1), nullptr);
    ASSERT_NE(document.find(pin2), nullptr);
    EXPECT_EQ(document.children_of(component).size(), 2);
}
