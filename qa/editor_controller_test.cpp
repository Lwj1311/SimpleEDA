#include <gtest/gtest.h>

#include "editor_controller.h"
#include "component_library.h"
#include "interactions/base_action.h"
#include "interactions/place_component_action.h"
#include "interactions/select_action.h"
#include "tool_manager.h"
#include <QAction>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMimeData>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace eda::core;

TEST(EditorControllerTest, EditMoveDeleteUndoRedoKeepsIdsAndIndex)
{
    EditorController editor;
    const ObjectId line = editor.add_line(Point2(0, 0), Point2(10, 0));
    const ObjectId rectangle = editor.add_rectangle(Point2(2, 2), Point2(6, 8));
    const ObjectId point = editor.add_point(Point2(-4, 3));
    ASSERT_TRUE(line && rectangle && point);
    EXPECT_EQ(editor.document().size(), 3);
    EXPECT_TRUE(editor.is_dirty());

    editor.select_all();
    EXPECT_EQ(editor.selected_ids().size(), 3);
    editor.move_selected(Vector2(20, 30));
    EXPECT_EQ(editor.hit_test(Point2(25, 30)), line);
    EXPECT_EQ(editor.hit_test(Point2(5, 0)), ObjectId{});

    editor.undo();
    EXPECT_EQ(editor.hit_test(Point2(5, 0)), line);
    editor.redo();
    EXPECT_EQ(editor.hit_test(Point2(25, 30)), line);

    editor.delete_selection();
    EXPECT_TRUE(editor.document().empty());
    EXPECT_TRUE(editor.selected_ids().empty());
    editor.undo();
    ASSERT_EQ(editor.document().size(), 3);
    EXPECT_NE(editor.document().find(line), nullptr);
    EXPECT_NE(editor.document().find(rectangle), nullptr);
    EXPECT_NE(editor.document().find(point), nullptr);
    editor.redo();
    EXPECT_TRUE(editor.document().empty());
}

TEST(EditorControllerTest, FilterPrunesSelectionAndControllersAreIndependent)
{
    EditorController first;
    EditorController second;
    const ObjectId line = first.add_line(Point2(0, 0), Point2(1, 1));
    first.add_rectangle(Point2(0, 0), Point2(2, 2));
    second.add_point(Point2(9, 9));

    first.select_all();
    SELECTION_MASK filter;
    filter.rectangle = false;
    filter.point = false;
    first.set_filter(filter);
    first.select_all();
    EXPECT_EQ(first.selected_ids(), std::vector<ObjectId>({line}));
    EXPECT_EQ(second.document().size(), 1);

    first.undo();
    EXPECT_EQ(first.document().size(), 1);
    EXPECT_EQ(second.document().size(), 1);
    EXPECT_TRUE(second.can_undo());
}

TEST(EditorControllerTest, JsonRoundTripAndFailedOpenPreserveState)
{
    const auto directory = std::filesystem::temp_directory_path();
    const auto valid = directory / "simpleeda_editor_roundtrip.json";
    const auto invalid = directory / "simpleeda_editor_invalid.json";
    EditorController editor;
    const ObjectId line = editor.add_line(Point2(-2, 3), Point2(8, 9));
    editor.add_point(Point2(4, 5));
    const auto original = editor.document().objects();

    QString error;
    ASSERT_TRUE(editor.save_file_as(QString::fromStdWString(valid.wstring()), &error)) << error.toStdString();
    EXPECT_FALSE(editor.is_dirty());

    {
        std::ofstream stream(invalid);
        stream << "{ not valid json";
    }
    const auto revision = editor.document().revision();
    EXPECT_FALSE(editor.open_file(QString::fromStdWString(invalid.wstring()), &error));
    EXPECT_FALSE(error.isEmpty());
    EXPECT_EQ(editor.document().revision(), revision);
    EXPECT_TRUE(editor.document().objects() == original);

    EditorController loaded;
    ASSERT_TRUE(loaded.open_file(QString::fromStdWString(valid.wstring()), &error)) << error.toStdString();
    EXPECT_TRUE(loaded.document().objects() == original);
    EXPECT_EQ(loaded.document().next_id(), editor.document().next_id());
    EXPECT_EQ(loaded.hit_test(Point2(0, 4.5)), line);

    std::filesystem::remove(valid);
    std::filesystem::remove(invalid);
}

TEST(ToolControllerTest, CancelDrawAndDragDoNotChangeDocumentOrHistory)
{
    EditorController editor;
    ToolController tools(editor);
    tools.line_action()->trigger();
    auto* tool = tools.current_action();
    ASSERT_NE(tool, nullptr);
    tool->on_mouse_press(QPoint(0, 0), Point2(0, 0), Qt::LeftButton, {});
    EXPECT_EQ(tool->preview().size(), 1);
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    tool->on_key_press(escape);
    EXPECT_TRUE(editor.document().empty());
    EXPECT_FALSE(editor.can_undo());

    const ObjectId id = editor.add_line(Point2(0, 0), Point2(10, 0));
    editor.select_only(id);
    tool = tools.current_action();
    tool->on_mouse_press(QPoint(0, 0), Point2(5, 0), Qt::LeftButton, {});
    tool->on_mouse_move(QPoint(30, 0), Point2(8, 0), {});
    ASSERT_FALSE(tool->preview().empty());
    QKeyEvent cancelDrag(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    tool->on_key_press(cancelDrag);
    EXPECT_TRUE(editor.document().find(id)->entity == (Entity{Line{Point2(0, 0), Point2(10, 0)}}));
    EXPECT_TRUE(editor.can_undo());
    EXPECT_TRUE(editor.can_redo() == false);
}

TEST(EditorControllerTest, PlaceComponentIsOneTransactionAndPinWinsHitTest)
{
    EditorController editor;
    const auto& templates = builtin_component_templates();
    ASSERT_FALSE(templates.empty());
    const COMPONENT_TEMPLATE& resistor = templates.front();

    Component component = resistor.prototype;
    component.position = Point2(10.0, 20.0);
    component.reference =
        editor.document().next_reference(resistor.reference_prefix.toStdString());
    // 模板引脚是本地偏移，文档存世界坐标，放置工具负责换算。
    std::vector<Pin> world_pins = resistor.pins;
    for (auto& pin : world_pins) {
        pin.position += Vector2(10.0, 20.0);
    }
    const ObjectId id = editor.place_component(component, world_pins);
    ASSERT_TRUE(id);
    EXPECT_EQ(editor.document().size(), 3u);
    EXPECT_EQ(editor.document().revision(), 1u);
    EXPECT_EQ(editor.document().next_reference("R"), "R2");

    const auto children = editor.document().children_of(id);
    ASSERT_EQ(children.size(), 2u);
    const auto* pin = std::get_if<Pin>(&editor.document().find(children[0])->entity);
    ASSERT_NE(pin, nullptr);
    // 引脚与器件重叠时，引脚优先被选中。
    EXPECT_EQ(editor.hit_test(pin->position), children[0]);
    EXPECT_EQ(editor.hit_test(Point2(10.0, 20.0)), id);

    // 拖动 Pin 实际移动父器件，不产生游离 Pin。
    const Point2 pin_before = pin->position;
    editor.select_only(children[0]);
    editor.move_selected(Vector2(5.0, 0.0));
    const auto* component_after = std::get_if<Component>(&editor.document().find(id)->entity);
    ASSERT_NE(component_after, nullptr);
    EXPECT_DOUBLE_EQ(component_after->position.x(), 15.0);
    EXPECT_DOUBLE_EQ(std::get<Pin>(editor.document().find(children[0])->entity).position.x(),
                     pin_before.x() + 5.0);

    // 旋转 4 次回到 0°，Pin 世界坐标还原。
    editor.select_only(id);
    std::vector<Point2> rotated_pins;
    for (const ObjectId pin_id : children) {
        rotated_pins.push_back(std::get<Pin>(editor.document().find(pin_id)->entity).position);
    }
    for (int step = 0; step < 4; ++step) {
        editor.rotate_selected_component(1);
    }
    const auto* rotated = std::get_if<Component>(&editor.document().find(id)->entity);
    ASSERT_NE(rotated, nullptr);
    EXPECT_DOUBLE_EQ(rotated->rotation, 0.0);
    for (std::size_t index = 0; index < children.size(); ++index) {
        const Point2 current =
            std::get<Pin>(editor.document().find(children[index])->entity).position;
        EXPECT_NEAR(current.x(), rotated_pins[index].x(), 1e-9);
        EXPECT_NEAR(current.y(), rotated_pins[index].y(), 1e-9);
    }

    // 一次放置 = 一步撤销；全部撤销后文档清空。
    for (int step = 0; step < 8; ++step) {
        editor.undo();
    }
    EXPECT_TRUE(editor.document().empty());
}

TEST(ToolControllerTest, PlaceActionIsContinuousAndEscapeReturnsToSelect)
{
    EditorController editor;
    ToolController tools(editor);
    ASSERT_GE(tools.place_actions().size(), 1);

    tools.place_actions().front()->trigger();
    auto* action = tools.current_action();
    ASSERT_NE(dynamic_cast<PLACE_COMPONENT_ACTION*>(action), nullptr);

    action->on_mouse_move(QPoint(0, 0), Point2(10.0, 20.0), {});
    EXPECT_FALSE(action->preview().empty());

    QKeyEvent rotate(QEvent::KeyPress, Qt::Key_R, Qt::NoModifier);
    action->on_key_press(rotate);

    action->on_mouse_press(QPoint(0, 0), Point2(10.0, 20.0), Qt::LeftButton, {});
    ASSERT_EQ(editor.document().size(), 3u);

    // 连续放置：无需再次选择工具即可放置第二个器件。
    action->on_mouse_press(QPoint(0, 0), Point2(30.0, 20.0), Qt::LeftButton, {});
    ASSERT_EQ(editor.document().size(), 6u);
    EXPECT_EQ(tools.current_action(), action);

    std::vector<std::string> references;
    for (const auto& [id, object] : editor.document().objects()) {
        (void)id;
        if (const auto* component = std::get_if<Component>(&object.entity)) {
            references.push_back(component->reference);
            EXPECT_NEAR(std::remainder(component->position.x(), 1.27), 0.0, 1e-9);
            EXPECT_NEAR(std::remainder(component->position.y(), 1.27), 0.0, 1e-9);
        }
    }
    ASSERT_EQ(references.size(), 2u);
    EXPECT_EQ(references[0], "R1");
    EXPECT_EQ(references[1], "R2");

    const std::uint64_t revision = editor.document().revision();
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    action->on_key_press(escape);
    QCoreApplication::processEvents();
    EXPECT_NE(dynamic_cast<SELECT_ACTION*>(tools.current_action()), nullptr);
    EXPECT_EQ(editor.document().revision(), revision);
}

TEST(ComponentLibraryTest, MimeRoundTrip)
{
    const std::unique_ptr<QMimeData> data(make_component_mime_data(2));
    ASSERT_NE(data, nullptr);
    EXPECT_EQ(component_index_from_mime(data.get()), 2);

    QMimeData empty;
    EXPECT_EQ(component_index_from_mime(&empty), -1);
    EXPECT_EQ(component_index_from_mime(nullptr), -1);

    // 载荷不是整数时解析失败。
    QMimeData malformed;
    malformed.setData(component_mime_type(), QByteArrayLiteral("abc"));
    EXPECT_EQ(component_index_from_mime(&malformed), -1);
}

TEST(ToolControllerTest, DropPlacesComponentAtPointAndStaysContinuous)
{
    EditorController editor;
    ToolController tools(editor);

    tools.place_component_at(0, Point2(12.7, 25.4));
    ASSERT_EQ(editor.document().size(), 3u);
    ASSERT_NE(dynamic_cast<PLACE_COMPONENT_ACTION*>(tools.current_action()), nullptr);

    const Component* placed = nullptr;
    for (const auto& [id, object] : editor.document().objects()) {
        (void)id;
        if (const auto* component = std::get_if<Component>(&object.entity)) {
            placed = component;
        }
    }
    ASSERT_NE(placed, nullptr);
    EXPECT_DOUBLE_EQ(placed->position.x(), 12.7);
    EXPECT_DOUBLE_EQ(placed->position.y(), 25.4);
    EXPECT_EQ(placed->reference, "R1");

    // 非法下标不应改变文档。
    const std::uint64_t revision = editor.document().revision();
    tools.place_component_at(99, Point2(0.0, 0.0));
    EXPECT_EQ(editor.document().revision(), revision);
    EXPECT_EQ(editor.document().size(), 3u);

    // 负下标同样被忽略。
    tools.place_component_at(-1, Point2(0.0, 0.0));
    EXPECT_EQ(editor.document().revision(), revision);
    EXPECT_EQ(editor.document().size(), 3u);
}

int main(int argc, char** argv)
{
    QGuiApplication application(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
