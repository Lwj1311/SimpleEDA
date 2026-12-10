#include <gtest/gtest.h>

#include "core/commands.h"

using namespace eda::core;

namespace {

ObjectId add_via_history(Document& document, CommandHistory& history, Entity entity) {
    const ChangeSet changes = history.add(document, std::move(entity));
    EXPECT_FALSE(changes.added.empty());
    return changes.added.front();
}

} // namespace

TEST(CommandHistoryTest, AddUndoRedoKeepsTheSameId) {
    Document document;
    CommandHistory history;
    const ObjectId id = add_via_history(document, history, Line{Point2(0, 0), Point2(10, 0)});
    EXPECT_EQ(document.size(), 1);
    EXPECT_EQ(history.undo_size(), 1);

    history.undo(document);
    EXPECT_TRUE(document.empty());
    EXPECT_EQ(history.redo_size(), 1);

    history.redo(document);
    ASSERT_NE(document.find(id), nullptr);
    EXPECT_EQ(document.find(id)->id, id);
    EXPECT_EQ(document.size(), 1);
}

TEST(CommandHistoryTest, BatchRemoveIsOneUndoStepAndRestoresOriginalIds) {
    Document document;
    CommandHistory history;
    const ObjectId first = add_via_history(document, history, Line{Point2(0, 0), Point2(1, 0)});
    const ObjectId second = add_via_history(document, history, Point{Point2(2, 2)});
    add_via_history(document, history, Rectangle{Point2(3, 3), Vector2(1, 1)});
    const std::size_t before = history.undo_size();

    history.remove(document, {first, second, ObjectId{}});
    EXPECT_EQ(document.size(), 1);
    EXPECT_EQ(history.undo_size(), before + 1);

    history.undo(document);
    ASSERT_EQ(document.size(), 3);
    ASSERT_NE(document.find(first), nullptr);
    ASSERT_NE(document.find(second), nullptr);
    EXPECT_DOUBLE_EQ(std::get<Line>(document.find(first)->entity).end.x(), 1.0);

    history.redo(document);
    EXPECT_EQ(document.size(), 1);
    EXPECT_EQ(document.find(first), nullptr);
    EXPECT_EQ(document.find(second), nullptr);
}

TEST(CommandHistoryTest, BatchMoveUndoRedoAppliesToAllSelectedObjects) {
    Document document;
    CommandHistory history;
    const ObjectId line = add_via_history(document, history, Line{Point2(0, 0), Point2(10, 0)});
    const ObjectId point = add_via_history(document, history, Point{Point2(5, 5)});
    const std::size_t before = history.undo_size();

    history.move(document, {line, point}, Vector2(15, -4));
    EXPECT_EQ(history.undo_size(), before + 1);
    EXPECT_DOUBLE_EQ(std::get<Line>(document.find(line)->entity).start.x(), 15.0);
    EXPECT_DOUBLE_EQ(std::get<Point>(document.find(point)->entity).position.y(), 1.0);

    history.undo(document);
    EXPECT_DOUBLE_EQ(std::get<Line>(document.find(line)->entity).start.x(), 0.0);
    EXPECT_DOUBLE_EQ(std::get<Point>(document.find(point)->entity).position.y(), 5.0);

    history.redo(document);
    EXPECT_DOUBLE_EQ(std::get<Line>(document.find(line)->entity).start.x(), 15.0);
    EXPECT_DOUBLE_EQ(std::get<Point>(document.find(point)->entity).position.y(), 1.0);
}

TEST(CommandHistoryTest, UpdateUndoRestoresPreviousGeometryAndStyle) {
    Document document;
    CommandHistory history;
    const ObjectId id = add_via_history(document, history, Line{Point2(0, 0), Point2(1, 1)});
    const Object original = *document.find(id);

    Object updated = original;
    updated.entity = Rectangle{Point2(-2, 3), Vector2(4, 5)};
    updated.style = Style{0x11223344, 0x55667788, 0.9};
    history.update(document, updated);
    EXPECT_TRUE(*document.find(id) == updated);

    history.undo(document);
    EXPECT_TRUE(*document.find(id) == original);

    history.redo(document);
    EXPECT_TRUE(*document.find(id) == updated);
}

TEST(CommandHistoryTest, NewCommandClearsRedoStack) {
    Document document;
    CommandHistory history;
    add_via_history(document, history, Point{Point2(0, 0)});
    history.undo(document);
    EXPECT_TRUE(history.can_redo());

    add_via_history(document, history, Point{Point2(4, 4)});
    EXPECT_FALSE(history.can_redo());
    EXPECT_EQ(history.redo_size(), 0);
}

TEST(CommandHistoryTest, EmptyHistoryAndClearAreSafe) {
    Document document;
    CommandHistory history;
    EXPECT_FALSE(history.can_undo());
    EXPECT_FALSE(history.can_redo());
    EXPECT_TRUE(history.undo(document).empty());
    EXPECT_TRUE(history.redo(document).empty());

    const ObjectId id = add_via_history(document, history, Point{Point2(1, 1)});
    history.clear();
    EXPECT_FALSE(history.can_undo());
    EXPECT_NE(document.find(id), nullptr);
}

namespace {

ObjectId first_junction(const Document& document) {
    for (const auto& [id, object] : document.objects()) {
        if (std::holds_alternative<Junction>(object.entity)) {
            return id;
        }
    }
    return ObjectId{};
}

} // namespace

TEST(CommandHistoryTest, DeletingWireCleansJunctionNoLongerNeeded) {
    Document document;
    CommandHistory history;
    const ObjectId horizontal =
        history.add_wire(document, Wire{Point2(0, 0), Point2(10, 0)}, {}).added.front();
    const ObjectId vertical =
        history.add_wire(document, Wire{Point2(5, -5), Point2(5, 5)}, {Junction{Point2(5, 0)}})
            .added.front();
    const ObjectId junction = first_junction(document);
    ASSERT_TRUE(junction);

    // 删除无关导线不应影响该连接点。
    const ObjectId unrelated =
        history.add_wire(document, Wire{Point2(20, 0), Point2(30, 0)}, {}).added.front();
    history.remove(document, unrelated);
    EXPECT_NE(document.find(junction), nullptr);

    // 删除水平导线后，剩余竖直导线只是穿过该点，连接点不再需要。
    history.remove(document, horizontal);
    EXPECT_EQ(document.find(horizontal), nullptr);
    EXPECT_EQ(document.find(junction), nullptr);
    EXPECT_NE(document.find(vertical), nullptr);
}

TEST(CommandHistoryTest, DeletingWiresUndoRestoresCleanedJunctions) {
    Document document;
    CommandHistory history;
    const ObjectId horizontal =
        history.add_wire(document, Wire{Point2(0, 0), Point2(10, 0)}, {}).added.front();
    const ObjectId vertical =
        history.add_wire(document, Wire{Point2(5, -5), Point2(5, 5)}, {Junction{Point2(5, 0)}})
            .added.front();
    const ObjectId junction = first_junction(document);
    ASSERT_TRUE(junction);

    // 两条导线一起删除时，连接点应随同删除，并作为同一步撤销恢复。
    history.remove(document, {horizontal, vertical});
    EXPECT_TRUE(document.empty());

    history.undo(document);
    EXPECT_EQ(document.size(), 3u);
    EXPECT_NE(document.find(horizontal), nullptr);
    EXPECT_NE(document.find(vertical), nullptr);
    EXPECT_NE(document.find(junction), nullptr);

    history.redo(document);
    EXPECT_TRUE(document.empty());
}
