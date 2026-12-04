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
