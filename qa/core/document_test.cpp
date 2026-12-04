#include <gtest/gtest.h>

#include "core/document.h"

#include <limits>
#include <type_traits>
#include <utility>

using namespace eda::core;

namespace {

Line line(double x1, double y1, double x2, double y2) {
    return Line{Point2(x1, y1), Point2(x2, y2)};
}

ObjectId added_id(const ChangeSet& changes) {
    EXPECT_EQ(changes.added.size(), 1);
    return changes.added.front();
}

static_assert(std::is_same_v<decltype(std::declval<Document&>().find(ObjectId{1})),
                             const Object*>);
static_assert(std::is_const_v<std::remove_reference_t<
                  decltype(std::declval<Document&>().objects())>>);

TEST(DocumentTest, IdsAreUniqueAndRestoreDoesNotReuseOrRewindIds) {
    Document document;
    const ObjectId first = added_id(document.add(line(0, 0, 1, 0)));
    const ObjectId second = added_id(document.add(Point{Point2(2, 3)}));
    EXPECT_EQ(first.value, 1);
    EXPECT_EQ(second.value, 2);

    const Object removed = *document.find(first);
    EXPECT_EQ(document.remove(first).removed, std::vector<ObjectId>{first});
    const ObjectId third = added_id(document.add(Rectangle{Point2(4, 5), Vector2(6, 7)}));
    EXPECT_EQ(third.value, 3);
    EXPECT_EQ(document.next_id().value, 4);

    const ChangeSet restored = document.restore(removed);
    EXPECT_EQ(restored.added, std::vector<ObjectId>{first});
    EXPECT_EQ(document.next_id().value, 4);
    EXPECT_EQ(document.size(), 3);
    EXPECT_TRUE(*document.find(first) == removed);
}

TEST(DocumentTest, BatchMoveAndRemoveCommitOneRevision) {
    Document document;
    const ObjectId first = added_id(document.add(line(0, 0, 1, 0)));
    const ObjectId second = added_id(document.add(Point{Point2(2, 3)}));
    const ObjectId third = added_id(document.add(Rectangle{Point2(4, 5), Vector2(6, 7)}));
    const std::uint64_t initial_revision = document.revision();

    const ChangeSet moved = document.move({third, first, third, ObjectId{}}, Vector2(10, 20));
    EXPECT_EQ(moved.revision, initial_revision + 1);
    EXPECT_EQ(document.revision(), initial_revision + 1);
    EXPECT_EQ(moved.updated, (std::vector<ObjectId>{first, third}));
    EXPECT_DOUBLE_EQ(std::get<Line>(document.find(first)->entity).start.x(), 10.0);
    EXPECT_DOUBLE_EQ(std::get<Rectangle>(document.find(third)->entity).position.y(), 25.0);
    EXPECT_DOUBLE_EQ(std::get<Point>(document.find(second)->entity).position.x(), 2.0);

    const ChangeSet removed = document.remove({second, first, second});
    EXPECT_EQ(removed.revision, initial_revision + 2);
    EXPECT_EQ(document.revision(), initial_revision + 2);
    EXPECT_EQ(removed.removed, (std::vector<ObjectId>{first, second}));
    EXPECT_EQ(document.size(), 1);
}

TEST(DocumentTest, NoOpAndInvalidOperationsDoNotPartiallyChangeDocument) {
    Document document;
    const ObjectId id = added_id(document.add(line(0, 0, 1, 1)));
    const std::uint64_t revision = document.revision();

    EXPECT_TRUE(document.move(id, Vector2::Zero()).empty());
    EXPECT_TRUE(document.remove(ObjectId{999}).empty());
    EXPECT_TRUE(document.update(*document.find(id)).empty());
    EXPECT_EQ(document.revision(), revision);

    Object invalid = *document.find(id);
    std::get<Line>(invalid.entity).start.x() = std::numeric_limits<double>::infinity();
    EXPECT_THROW(document.update(invalid), std::invalid_argument);
    EXPECT_EQ(document.revision(), revision);
    EXPECT_TRUE(std::get<Line>(document.find(id)->entity).start.allFinite());
}

TEST(DocumentTest, UpdateReplacesGeometryStyleAndFlagsAsOneChange) {
    Document document;
    const ObjectId id = added_id(document.add(line(0, 0, 1, 1)));
    Object replacement = *document.find(id);
    replacement.entity = Rectangle{Point2(-3, 4), Vector2(8, -2)};
    replacement.style = Style{0x11223344, 0x55667788, 0.75};
    replacement.visible = false;
    replacement.locked = true;

    const ChangeSet changes = document.update(replacement);
    EXPECT_EQ(changes.updated, std::vector<ObjectId>{id});
    EXPECT_TRUE(changes.added.empty());
    EXPECT_TRUE(changes.removed.empty());
    EXPECT_TRUE(*document.find(id) == replacement);
}

TEST(GeometryTest, HitAndIntersectionUseLineAndRectangleGeometry) {
    Object object{ObjectId{1}, line(0, 0, 10, 0), Style{0, 0, 0.0}, true, false};
    EXPECT_TRUE(hit_test(object, Point2(5, 0.2), 0.25));
    EXPECT_FALSE(hit_test(object, Point2(5, 0.3), 0.25));
    EXPECT_TRUE(intersects(object, make_rect(Point2(4, -1), Point2(6, 1))));
    EXPECT_FALSE(intersects(object, make_rect(Point2(4, 2), Point2(6, 3))));

    object.entity = Rectangle{Point2(5, 5), Vector2(-2, 3)};
    EXPECT_TRUE(bounds(object).contains(Point2(3, 5)));
    EXPECT_TRUE(hit_test(object, Point2(4, 6)));
}

} // namespace
