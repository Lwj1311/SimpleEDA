#include "core/geometry.h"
#include "core/io/json_fields.h"
#include "core/io/schematic_json.h"
#include "core/object.h"
#include "core/symbol_registry.h"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <cmath>
#include <string>

namespace eda::core {
namespace {

const Style kShapeStyle{0xFF112233u, 0x00000000u, 2.0};

TEST(ShapeModelTest, SevenPrimitivesHaveFiniteWorldBounds) {
    const Shape shapes[] = {
        Line{Point2(0.0, 0.0), Point2(3.0, 1.0)},
        Rectangle{Point2(-1.0, -2.0), Vector2(4.0, 3.0)},
        Point{Point2(2.0, -1.0)},
        Circle{Point2(1.0, 2.0), 3.0},
        Arc{Point2(0.0, 0.0), 5.0, 10.0, 120.0},
        Polyline{{{0.0, 0.0}, {1.0, 2.0}, {3.0, -1.0}}, false},
        Spline{{{0.0, 0.0}, {1.0, 2.0}, {3.0, -1.0}}},
    };

    for (const Shape& shape : shapes) {
        const Rect2 bounds = transformed_bounds(shape, Point2(10.0, 20.0), 30.0, true);
        EXPECT_FALSE(bounds.isEmpty());
        EXPECT_TRUE(bounds.min().allFinite());
        EXPECT_TRUE(bounds.max().allFinite());
    }
}

TEST(ShapeModelTest, CircleBoundsUseRadiusAroundTransformedCenter) {
    const Circle circle{Point2(1.0, 2.0), 3.0};
    const Rect2 bounds = transformed_bounds(circle, Point2(10.0, 20.0), 0.0, false);

    EXPECT_DOUBLE_EQ(bounds.min().x(), 8.0);
    EXPECT_DOUBLE_EQ(bounds.min().y(), 19.0);
    EXPECT_DOUBLE_EQ(bounds.max().x(), 14.0);
    EXPECT_DOUBLE_EQ(bounds.max().y(), 25.0);
}

TEST(ShapeModelTest, MirroredArcKeepsTheSameSegment) {
    // 0°→90° 的弧镜像后应落在 90°→180°，而不是补成另一段弧。
    const Arc arc{Point2(0.0, 0.0), 5.0, 0.0, 90.0};
    const Rect2 bounds = transformed_bounds(arc, Point2::Zero(), 0.0, true);

    EXPECT_NEAR(bounds.min().x(), -5.0, 1e-6);
    EXPECT_NEAR(bounds.min().y(), 0.0, 1e-6);
    EXPECT_NEAR(bounds.max().x(), 0.0, 1e-6);
    EXPECT_NEAR(bounds.max().y(), 5.0, 1e-6);
}

TEST(ShapeModelTest, ComponentEqualityUsesSectionContentNotPointerIdentity) {
    Component first;
    first.set_shapes({Rectangle{Point2(-2.0, -1.0), Vector2(4.0, 2.0)}});
    Component second;
    second.set_shapes({Rectangle{Point2(-2.0, -1.0), Vector2(4.0, 2.0)}});

    ASSERT_NE(first.section_body.get(), second.section_body.get());
    EXPECT_EQ(first, second);

    second.set_shapes({Circle{Point2(0.0, 0.0), 1.0}});
    EXPECT_NE(first, second);
}

TEST(ShapeModelTest, StyledBodyRoundTripsThroughSchematicJson) {
    Document document;
    Component component;
    component.reference = "U1";
    component.set_styled_shapes({
        StyledShape{Rectangle{Point2(-2.0, -1.0), Vector2(4.0, 2.0)}, kShapeStyle},
        StyledShape{Arc{Point2(0.0, 0.0), 1.5, 0.0, 180.0},
                    Style{0xFFAABBCCu, 0x00000000u, 0.5}},
        StyledShape{Polyline{{{0.0, 0.0}, {1.0, 1.0}}, true}, kShapeStyle},
        StyledShape{Spline{{{0.0, 0.0}, {1.0, 2.0}, {2.0, 0.0}}}, kShapeStyle},
    });
    document.add_component(component, {});

    const Document loaded = from_json(to_json(document));
    const Object* object = loaded.find(ObjectId{1});
    ASSERT_NE(object, nullptr);
    const Component* restored = std::get_if<Component>(&object->entity);
    ASSERT_NE(restored, nullptr);
    ASSERT_EQ(restored->body_shapes().size(), 4u);

    EXPECT_EQ(std::get<Rectangle>(restored->body_shapes()[0].shape).size.x(), 4.0);
    EXPECT_EQ(std::get<Arc>(restored->body_shapes()[1].shape).end_angle, 180.0);
    EXPECT_TRUE(std::get<Polyline>(restored->body_shapes()[2].shape).closed);
    EXPECT_EQ(restored->body_shapes()[3].shape.index(), 6u);
    EXPECT_EQ(restored->body_shapes()[1].style.stroke_color, 0xFFAABBCCu);
    EXPECT_DOUBLE_EQ(restored->body_shapes()[1].style.line_width, 0.5);
}

TEST(ShapeModelTest, LegacyBodyWithoutStyleFallsBackToObjectStyle) {
    Document document;
    Component component;
    component.reference = "U1";
    component.set_shapes({Rectangle{Point2(-2.0, -1.0), Vector2(4.0, 2.0)}});
    document.add_component(component, {});

    Json root = Json::parse(to_json(document));
    root["objects"][0]["style"] = Json{{"stroke_color", 0xFF445566u},
                                       {"fill_color", 0u},
                                       {"line_width", 1.25}};
    root["objects"][0]["body"][0].erase("style");

    const Document loaded = from_json(root.dump());
    const Component* restored =
        std::get_if<Component>(&loaded.find(ObjectId{1})->entity);
    ASSERT_NE(restored, nullptr);
    ASSERT_EQ(restored->body_shapes().size(), 1u);
    EXPECT_EQ(restored->body_shapes()[0].style.stroke_color, 0xFF445566u);
    EXPECT_DOUBLE_EQ(restored->body_shapes()[0].style.line_width, 1.25);
}

TEST(ShapeModelTest, DocumentDeduplicatesIdenticalSectionsOnLoad) {
    Document document;
    Component first;
    first.reference = "U1";
    first.set_shapes({Rectangle{Point2(-2.0, -1.0), Vector2(4.0, 2.0)}});
    Component second;
    second.reference = "U2";
    second.set_shapes({Rectangle{Point2(-2.0, -1.0), Vector2(4.0, 2.0)}});
    document.add_component(first, {});
    document.add_component(second, {});

    const Document loaded = from_json(to_json(document));
    ASSERT_EQ(loaded.symbol_registry().size(), 1u);

    const Component* loaded_first =
        std::get_if<Component>(&loaded.find(ObjectId{1})->entity);
    const Component* loaded_second =
        std::get_if<Component>(&loaded.find(ObjectId{2})->entity);
    ASSERT_NE(loaded_first, nullptr);
    ASSERT_NE(loaded_second, nullptr);
    EXPECT_EQ(loaded_first->section_body.get(), loaded_second->section_body.get());
}

TEST(ShapeModelTest, SymbolRegistryReturnsSamePointerForSameContent) {
    SymbolRegistry registry;
    SymbolSection first;
    first.body = {StyledShape{Circle{Point2(0.0, 0.0), 2.0}, kShapeStyle}};
    SymbolSection second = first;

    const auto first_pointer = registry.intern(first);
    const auto second_pointer = registry.intern(second);
    EXPECT_EQ(first_pointer.get(), second_pointer.get());

    second.body[0].style.stroke_color = 0xFF000000u;
    EXPECT_NE(registry.intern(second).get(), first_pointer.get());
    EXPECT_EQ(registry.size(), 2u);
}

} // namespace
} // namespace eda::core
