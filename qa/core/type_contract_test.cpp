#include <gtest/gtest.h>

#include "core/object.h"

#include <array>
#include <string_view>
#include <variant>

using namespace eda::core;

namespace {

constexpr std::array<std::string_view, 19> kExpectedNames = {
    "line",         "rectangle",   "point",        "circle",       "arc",
    "polyline",     "spline",      "component",    "pin",          "wire",
    "junction",     "netlabel",    "port",         "sheet_symbol", "sheet_entry",
    "bus",          "bus_entry",   "no_connect",   "text",
};

} // namespace

static_assert(std::variant_size_v<Entity> == 19);
static_assert(kTypeNames.size() == std::variant_size_v<Entity>);
static_assert(Primitive<Line>);
static_assert(Primitive<Rectangle>);
static_assert(Primitive<Point>);
static_assert(Primitive<Polyline>);
static_assert(Primitive<Spline>);
static_assert(!Primitive<int>);

TEST(TypeContractTest, TypeNamesCoverAllEntityKinds)
{
    for (std::size_t index = 0; index < kExpectedNames.size(); ++index) {
        const ObjectType type = static_cast<ObjectType>(index);
        EXPECT_EQ(type_name(type), kExpectedNames[index]) << "index " << index;
        EXPECT_EQ(kTypeNames[index], kExpectedNames[index]) << "index " << index;
    }
}

TEST(TypeContractTest, ElementOverloadsAreReachableDirectly)
{
    const Line line{Point2(0.0, 0.0), Point2(4.0, 3.0)};
    const Rect2 line_box = bounds(line);
    EXPECT_TRUE(line_box.min().isApprox(Point2(0.0, 0.0), 1e-9));
    EXPECT_TRUE(line_box.max().isApprox(Point2(4.0, 3.0), 1e-9));
    EXPECT_TRUE(is_valid(line));

    Circle circle;
    circle.center = Point2(2.0, 2.0);
    circle.radius = 1.5;
    EXPECT_TRUE(is_valid(circle));
    circle.radius = 0.0;
    EXPECT_FALSE(is_valid(circle));

    Polyline polyline;
    polyline.points = {Point2(0.0, 0.0), Point2(1.0, 0.0), Point2(1.0, 1.0)};
    translate(polyline, Vector2(2.0, 3.0));
    EXPECT_TRUE(polyline.points.front().isApprox(Point2(2.0, 3.0), 1e-9));
    EXPECT_TRUE(polyline.points.back().isApprox(Point2(3.0, 4.0), 1e-9));
}

TEST(TypeContractTest, InvalidElementStillHasFiniteBounds)
{
    Circle circle;
    circle.center = Point2(0.0, 0.0);
    circle.radius = 0.0;
    const Rect2 box = bounds(circle);
    EXPECT_TRUE(box.min().allFinite());
    EXPECT_TRUE(box.max().allFinite());

    Polyline empty;
    EXPECT_FALSE(is_valid(empty));
    EXPECT_TRUE(bounds(empty).isEmpty());
}
