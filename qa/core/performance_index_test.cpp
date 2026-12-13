#include <gtest/gtest.h>

#include "core/document.h"
#include "core/scene.h"

#include <string>
#include <vector>

using namespace eda::core;

namespace {

ObjectId add_component(Document& document, const std::string& reference) {
    Component component;
    component.reference = reference;
    component.position = Point2(0.0, 0.0);
    Pin pin;
    pin.number = "1";
    pin.position = Point2(0.0, 0.0);
    const ChangeSet changes = document.add_component(component, {pin});
    EXPECT_FALSE(changes.added.empty());
    return changes.added.front();
}

} // namespace

TEST(PerformanceIndexTest, ChildrenIndexFollowsParentChangesAndRemoval)
{
    Document document;
    const ObjectId first = add_component(document, "U1");
    const ObjectId second = add_component(document, "U2");
    const auto first_children = document.children_of(first);
    ASSERT_EQ(first_children.size(), 1u);

    const ObjectId pin_id = first_children.front();
    Object pin_object = *document.find(pin_id);
    std::get<Pin>(pin_object.entity).parent_id = second;
    document.update(pin_object);

    EXPECT_TRUE(document.children_of(first).empty());
    const auto second_children = document.children_of(second);
    ASSERT_EQ(second_children.size(), 2u);
    EXPECT_EQ(second_children.front(), pin_id);

    document.remove(second);
    EXPECT_TRUE(document.children_of(second).empty());
    EXPECT_EQ(document.find(pin_id), nullptr);
}

TEST(PerformanceIndexTest, NextReferenceUsesRegistryAndReusesFreedNumbers)
{
    Document document;
    const ObjectId first = add_component(document, "R1");
    const ObjectId third = add_component(document, "R3");

    EXPECT_EQ(document.next_reference("R"), "R4");

    document.remove(third);
    EXPECT_EQ(document.next_reference("R"), "R2");

    document.remove(first);
    EXPECT_EQ(document.next_reference("R"), "R1");

    add_component(document, "R12");
    EXPECT_EQ(document.next_reference("R"), "R13");
    EXPECT_EQ(document.next_reference("R1"), "R13");
}

TEST(PerformanceIndexTest, ApplyChangeHandlesFirstAddAndFarMove)
{
    Document document;
    Scene scene;
    scene.rebuild(document);

    const ChangeSet added = document.add(Point{Point2(1.0, 1.0)});
    const ObjectId point = added.added.front();
    scene.apply_change(document, added);
    EXPECT_EQ(scene.query_point(Point2(1.0, 1.0), 0.0), std::vector<ObjectId>{point});

    // 远距离移动会超出初始根范围，Scene 需要重新定根而不是丢对象。
    const ChangeSet moved = document.move(point, Vector2(1000.0, 1000.0));
    scene.apply_change(document, moved);
    EXPECT_TRUE(scene.query_point(Point2(1.0, 1.0), 0.0).empty());
    EXPECT_EQ(scene.query_point(Point2(1001.0, 1001.0), 0.0),
              std::vector<ObjectId>{point});
}

TEST(PerformanceIndexTest, ApplyChangeHandlesUpdatedGeometry)
{
    Document document;
    const ObjectId line = document.add(Line{Point2(0.0, 0.0), Point2(10.0, 0.0)}).added.front();

    Scene scene;
    scene.rebuild(document);
    EXPECT_EQ(scene.query_point(Point2(5.0, 0.0), 0.5), std::vector<ObjectId>{line});

    Object object = *document.find(line);
    std::get<Line>(object.entity).end = Point2(5.0, 5.0);
    const ChangeSet updated = document.update(object);
    scene.apply_change(document, updated);

    EXPECT_TRUE(scene.query_point(Point2(10.0, 0.0), 0.5).empty());
    EXPECT_EQ(scene.query_point(Point2(5.0, 5.0), 0.5), std::vector<ObjectId>{line});
}
