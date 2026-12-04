#include <gtest/gtest.h>

#include "core/scene.h"

#include <stdexcept>
#include <vector>

using namespace eda::core;

namespace {

ObjectId add(Document& document, Entity entity) {
    const ChangeSet changes = document.add(std::move(entity));
    EXPECT_FALSE(changes.added.empty());
    return changes.added.front();
}

std::vector<ObjectId> sorted(std::vector<ObjectId> ids) {
    std::sort(ids.begin(), ids.end());
    return ids;
}

} // namespace

TEST(SceneTest, RebuildIndexesAllObjectsAndDeduplicatesQueries) {
    Document document;
    const ObjectId line = add(document, Line{Point2(0, 0), Point2(10, 0)});
    const ObjectId rectangle = add(document, Rectangle{Point2(2, 2), Vector2(4, 4)});
    const ObjectId point = add(document, Point{Point2(5, 5)});

    Scene scene;
    scene.rebuild(document);
    EXPECT_EQ(scene.size(), 3);

    const auto all = scene.query(make_rect(Point2(-1, -1), Point2(20, 20)));
    EXPECT_EQ(all, sorted({line, rectangle, point}));
    EXPECT_EQ(std::adjacent_find(all.begin(), all.end()), all.end());

    const auto overlapping = scene.query(make_rect(Point2(4.5, 4.5), Point2(5.5, 5.5)));
    EXPECT_EQ(overlapping, sorted({rectangle, point}));
}

TEST(SceneTest, QueryUsesObjectBoundsAndPointTolerance) {
    Document document;
    add(document, Line{Point2(0, 0), Point2(10, 0)});
    const ObjectId far_point = add(document, Point{Point2(100, 100)});

    Scene scene;
    scene.rebuild(document);

    EXPECT_TRUE(scene.query(make_rect(Point2(4, 2), Point2(6, 3))).empty());
    EXPECT_EQ(scene.query(make_rect(Point2(4, -1), Point2(6, 1))).size(), 1);

    EXPECT_TRUE(scene.query_point(Point2(100, 100.5), 0.25).empty());
    EXPECT_EQ(scene.query_point(Point2(100, 100.5), 0.75),
              std::vector<ObjectId>{far_point});
    EXPECT_TRUE(scene.query(make_rect(Point2(-500, -500), Point2(-400, -400))).empty());
}

TEST(SceneTest, ApplyChangeRebuildsIndexAfterMoveAndRemove) {
    Document document;
    const ObjectId line = add(document, Line{Point2(0, 0), Point2(10, 0)});

    Scene scene;
    scene.rebuild(document);
    EXPECT_EQ(scene.query_point(Point2(5, 0), 0.5), std::vector<ObjectId>{line});

    const ChangeSet moved = document.move(line, Vector2(20, 30));
    scene.apply_change(document, moved);
    EXPECT_TRUE(scene.query_point(Point2(5, 0), 0.5).empty());
    EXPECT_EQ(scene.query_point(Point2(25, 30), 0.5), std::vector<ObjectId>{line});

    const ChangeSet removed = document.remove(line);
    scene.apply_change(document, removed);
    EXPECT_TRUE(scene.query_point(Point2(25, 30), 0.5).empty());
    EXPECT_EQ(scene.size(), 0);
}

TEST(SceneTest, EmptyDocumentAndUnchangedChangeSetAreSafe) {
    Document document;
    Scene scene;
    scene.rebuild(document);
    EXPECT_TRUE(scene.empty());
    EXPECT_TRUE(scene.query(make_rect(Point2(0, 0), Point2(1, 1))).empty());
    EXPECT_EQ(scene.tree_depth(), 0);

    const ObjectId id = add(document, Point{Point2(1, 1)});
    scene.rebuild(document);
    const std::uint64_t revision = document.revision();

    const ChangeSet no_change = document.move(id, Vector2::Zero());
    EXPECT_TRUE(no_change.empty());
    EXPECT_EQ(document.revision(), revision);
    scene.apply_change(document, no_change);
    EXPECT_EQ(scene.query_point(Point2(1, 1), 0.0), std::vector<ObjectId>{id});
}

TEST(SceneTest, DepthIsBoundedForDenseAndOverlappingObjects) {
    Document document;
    for (int index = 0; index < 200; ++index) {
        add(document, Point{Point2(index * 3.0, index * 2.0)});
    }
    for (int index = 0; index < 50; ++index) {
        add(document, Point{Point2(7, 7)});
    }

    SceneOptions options;
    options.max_depth = 3;
    options.node_capacity = 1;
    Scene scene(options);
    scene.rebuild(document);

    EXPECT_LT(scene.tree_depth(), options.max_depth + 1);
    EXPECT_EQ(scene.query_point(Point2(7, 7), 0.0).size(), 50);
}

TEST(SceneTest, InvalidOptionsAreRejected) {
    SceneOptions options;
    options.min_node_size = 0.0;
    EXPECT_THROW(Scene{options}, std::invalid_argument);

    options.min_node_size = 1.0;
    options.node_capacity = 0;
    EXPECT_THROW(Scene{options}, std::invalid_argument);
}
