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

TEST(EditorControllerTest, FilterAppliesToWireAndTextTypes)
{
    EditorController editor;
    const ObjectId wire = editor.add_wire(Point2(0, 0), Point2(5, 0));
    const ObjectId text = editor.add_text("note", Point2(1, 1));
    editor.select_all();
    ASSERT_EQ(editor.selected_ids().size(), 2u);

    // 关闭导线后，导线应被移出选择，但文档中的对象仍保留。
    SELECTION_MASK filter;
    filter.wire = false;
    editor.set_filter(filter);
    EXPECT_EQ(editor.selected_ids(), std::vector<ObjectId>({text}));
    EXPECT_NE(editor.document().find(wire), nullptr);

    filter.text = false;
    editor.set_filter(filter);
    EXPECT_TRUE(editor.selected_ids().empty());
}

TEST(EditorControllerTest, LockedObjectStaysSelectableButCannotMoveOrDelete)
{
    EditorController editor;
    const ObjectId line = editor.add_line(Point2(0, 0), Point2(10, 0));
    editor.select_only(line);
    editor.set_object_locked(line, true);

    // 锁定后仍保留选择并可按点位命中，否则无法在属性面板中解锁。
    EXPECT_TRUE(editor.is_selected(line));
    EXPECT_TRUE(editor.hit_test(Point2(5, 0)) == line);

    editor.move_selected(Vector2(1, 0));
    editor.delete_selection();
    ASSERT_NE(editor.document().find(line), nullptr);
    EXPECT_DOUBLE_EQ(std::get<Line>(editor.document().find(line)->entity).start.x(), 0.0);

    editor.set_object_locked(line, false);
    ASSERT_TRUE(editor.is_selected(line));
    editor.move_selected(Vector2(1, 0));
    EXPECT_DOUBLE_EQ(std::get<Line>(editor.document().find(line)->entity).start.x(), 1.0);
}

TEST(EditorControllerTest, HiddenObjectKeepsSelectionAndCanBeShownAgain)
{
    EditorController editor;
    const ObjectId line = editor.add_line(Point2(0, 0), Point2(10, 0));
    editor.select_only(line);

    editor.set_object_visible(line, false);
    ASSERT_NE(editor.document().find(line), nullptr);
    EXPECT_FALSE(editor.document().find(line)->visible);
    // 隐藏后保留选择以便立即取消隐藏，但不再参与点选。
    EXPECT_TRUE(editor.is_selected(line));
    EXPECT_FALSE(editor.hit_test(Point2(5, 0)));

    editor.show_all_objects();
    EXPECT_TRUE(editor.document().find(line)->visible);

    editor.undo();
    EXPECT_FALSE(editor.document().find(line)->visible);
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

TEST(EditorControllerTest, CopyPasteReassignsIdsReferencesAndPinParents)
{
    EditorController editor;
    Component component;
    component.reference = "R1";
    component.value = "10k";
    component.position = Point2(10, 10);
    Pin pin;
    pin.number = "1";
    pin.position = Point2(10, 10);
    const ObjectId original = editor.place_component(component, {pin});
    editor.add_line(Point2(0, 0), Point2(5, 0));

    editor.select_all();
    editor.copy_selection();
    EXPECT_TRUE(editor.can_paste());
    editor.paste_clipboard();

    // 原 Component+Pin+Line 共 3 个对象，粘贴后翻倍。
    ASSERT_EQ(editor.document().size(), 6);

    // 新器件位号自动分配为 R2，位置相对原件偏移一个粘贴步长。
    ObjectId pasted_id{};
    const Component* pasted_component = nullptr;
    for (const auto& [id, object] : editor.document().objects()) {
        if (id != original) {
            if (const auto* candidate = std::get_if<Component>(&object.entity)) {
                pasted_id = id;
                pasted_component = candidate;
            }
        }
    }
    ASSERT_NE(pasted_component, nullptr);
    EXPECT_EQ(pasted_component->reference, "R2");
    EXPECT_TRUE(pasted_component->position.isApprox(Point2(12.54, 7.46), 1e-9));

    // 新 Pin 的 parent_id 指向新器件，并同步偏移。
    const auto children = editor.document().children_of(pasted_id);
    ASSERT_EQ(children.size(), 1);
    const auto* pasted_pin =
        std::get_if<Pin>(&editor.document().find(children.front())->entity);
    ASSERT_NE(pasted_pin, nullptr);
    EXPECT_EQ(pasted_pin->parent_id, pasted_id);
    EXPECT_TRUE(pasted_pin->position.isApprox(Point2(12.54, 7.46), 1e-9));

    // 整份副本只占一步撤销。
    editor.undo();
    EXPECT_EQ(editor.document().size(), 3);
    editor.redo();
    EXPECT_EQ(editor.document().size(), 6);
}

TEST(EditorControllerTest, CutRemovesSelectionAndPasteRestoresWithOffset)
{
    EditorController editor;
    const ObjectId line = editor.add_line(Point2(0, 0), Point2(5, 0));
    editor.select_only(line);
    editor.cut_selection();
    EXPECT_TRUE(editor.document().empty());
    EXPECT_TRUE(editor.can_paste());

    editor.paste_clipboard();
    ASSERT_EQ(editor.document().size(), 1);
    const auto& [id, object] = *editor.document().objects().begin();
    (void)id;
    const auto* pasted = std::get_if<Line>(&object.entity);
    ASSERT_NE(pasted, nullptr);
    EXPECT_TRUE(pasted->start.isApprox(Point2(2.54, -2.54), 1e-9));
    EXPECT_TRUE(pasted->end.isApprox(Point2(7.54, -2.54), 1e-9));

    // 剪切与粘贴各占一步撤销。
    editor.undo();
    EXPECT_TRUE(editor.document().empty());
    editor.undo();
    ASSERT_EQ(editor.document().size(), 1);
}

TEST(EditorControllerTest, DuplicateSelectionPastesImmediatelyInOneUndoStep)
{
    EditorController editor;
    const ObjectId rect = editor.add_rectangle(Point2(0, 0), Point2(4, 2));
    editor.select_only(rect);
    editor.duplicate_selection();
    ASSERT_EQ(editor.document().size(), 2);
    editor.undo();
    EXPECT_EQ(editor.document().size(), 1);

    // 空选择时复制/重复不清空剪贴板，也不改变文档。
    editor.clear_selection();
    editor.copy_selection();
    EXPECT_TRUE(editor.can_paste());
    editor.duplicate_selection();
    EXPECT_EQ(editor.document().size(), 1);
}

TEST(EditorControllerTest, AlignSelectedMovesComponentsAndPinsInOneUndoStep)
{
    EditorController editor;
    const ObjectId first = editor.add_rectangle(Point2(0, 0), Point2(2, 2));
    const ObjectId second = editor.add_rectangle(Point2(6, 6), Point2(10, 8));
    Component component;
    component.reference = "U1";
    component.position = Point2(20, 0);
    Pin pin;
    pin.number = "1";
    pin.position = Point2(22, 0);
    const ObjectId device = editor.place_component(component, {pin});

    editor.select_all();
    editor.align_selected(AlignMode::Left);

    // 三者的包围盒左缘对齐到同一位置。
    const double aligned_x = bounds(*editor.document().find(first)).min().x();
    EXPECT_NEAR(bounds(*editor.document().find(second)).min().x(), aligned_x, 1e-9);
    EXPECT_NEAR(bounds(*editor.document().find(device)).min().x(), aligned_x, 1e-9);

    // Pin 与器件本体的位移完全一致。
    const auto* moved_component =
        std::get_if<Component>(&editor.document().find(device)->entity);
    ASSERT_NE(moved_component, nullptr);
    const auto children = editor.document().children_of(device);
    ASSERT_EQ(children.size(), 1);
    const auto* moved_pin = std::get_if<Pin>(&editor.document().find(children.front())->entity);
    ASSERT_NE(moved_pin, nullptr);
    EXPECT_TRUE((moved_pin->position - Point2(22, 0))
                    .isApprox(moved_component->position - Point2(20, 0), 1e-9));

    // 一步撤销全部还原。
    editor.undo();
    const auto* restored = std::get_if<Component>(&editor.document().find(device)->entity);
    EXPECT_TRUE(restored->position.isApprox(Point2(20, 0), 1e-9));
    EXPECT_TRUE(bounds(*editor.document().find(first)).min().isApprox(Point2(-0.1, -0.1), 1e-9));
}

TEST(EditorControllerTest, AlignTopAndHorizontalCenterUseGroupBounds)
{
    EditorController editor;
    const ObjectId first = editor.add_rectangle(Point2(0, 0), Point2(2, 2));
    const ObjectId second = editor.add_rectangle(Point2(6, 6), Point2(10, 8));
    editor.select_all();

    editor.align_selected(AlignMode::Top);
    const double top = bounds(*editor.document().find(second)).max().y();
    EXPECT_NEAR(bounds(*editor.document().find(first)).max().y(), top, 1e-9);

    editor.align_selected(AlignMode::HorizontalCenter);
    EXPECT_NEAR(bounds(*editor.document().find(first)).center().x(),
                bounds(*editor.document().find(second)).center().x(), 1e-9);

    // 单个选中对象不触发对齐。
    const std::uint64_t revision = editor.document().revision();
    editor.select_only(first);
    editor.align_selected(AlignMode::Bottom);
    EXPECT_EQ(editor.document().revision(), revision);
}

TEST(EditorControllerTest, AddTextPortBusSupportsUndoAndClipboard)
{
    EditorController editor;
    // 空文本/空端口名/零长总线均被忽略。
    EXPECT_FALSE(editor.add_text("", Point2(0, 0)));
    EXPECT_FALSE(editor.add_port("", Point2(0, 0)));
    EXPECT_FALSE(editor.add_bus(Point2(0, 0), Point2(0, 0)));
    EXPECT_FALSE(editor.add_bus_entry(Point2(0, 0), Point2(0, 0)));
    EXPECT_TRUE(editor.document().empty());

    const ObjectId text = editor.add_text("Note", Point2(1, 2));
    const ObjectId port = editor.add_port("P1", Point2(5, 5));
    const ObjectId bus = editor.add_bus(Point2(0, 0), Point2(10, 0), "A[3:0]");
    const ObjectId bus_entry = editor.add_bus_entry(Point2(5, 0), Point2(8, 3));
    ASSERT_TRUE(text && port && bus && bus_entry);
    EXPECT_EQ(editor.document().size(), 4);

    // 新实体走通用复制粘贴路径（ID 重分配 + 平移）。
    editor.select_all();
    editor.copy_selection();
    editor.paste_clipboard();
    EXPECT_EQ(editor.document().size(), 8);
    editor.undo();
    EXPECT_EQ(editor.document().size(), 4);

    // 四次放置各占一步撤销。
    editor.undo();
    EXPECT_EQ(editor.document().size(), 3);
}

TEST(EditorControllerTest, ZOrderControlsHitTestingAndUndo)
{
    EditorController editor;
    const ObjectId first = editor.add_line(Point2(0, 0), Point2(10, 0));
    const ObjectId second = editor.add_line(Point2(0, 0), Point2(10, 0));
    const ObjectId third = editor.add_line(Point2(0, 0), Point2(10, 0));
    // 默认 z_order 相同，新对象按较大的 ID 位于最上方。
    EXPECT_EQ(editor.hit_test(Point2(5, 0)), third);

    editor.select_only(first);
    editor.raise_selected();
    EXPECT_EQ(editor.document().find(first)->z_order, -1);
    EXPECT_EQ(editor.document().find(second)->z_order, -2);
    EXPECT_EQ(editor.document().find(third)->z_order, 0);
    editor.undo();
    EXPECT_EQ(editor.document().find(first)->z_order, 0);
    EXPECT_EQ(editor.document().find(second)->z_order, 0);

    editor.select_only(third);
    editor.lower_selected();
    EXPECT_EQ(editor.hit_test(Point2(5, 0)), second);
    EXPECT_EQ(editor.document().find(third)->z_order, -1);
    editor.undo();
    EXPECT_EQ(editor.hit_test(Point2(5, 0)), third);

    editor.select_only(first);
    editor.bring_selected_to_front();
    EXPECT_EQ(editor.hit_test(Point2(5, 0)), first);
    EXPECT_EQ(editor.document().find(first)->z_order, 0);
    EXPECT_EQ(editor.document().find(second)->z_order, -2);
    EXPECT_EQ(editor.document().find(third)->z_order, -1);

    // 调整后新增对象默认 z=0，并凭较大 ID 与当前顶层保持确定的先后关系。
    const ObjectId fourth = editor.add_line(Point2(0, 0), Point2(10, 0));
    EXPECT_EQ(editor.hit_test(Point2(5, 0)), fourth);
    editor.undo();
    EXPECT_EQ(editor.hit_test(Point2(5, 0)), first);

    editor.send_selected_to_back();
    EXPECT_EQ(editor.hit_test(Point2(5, 0)), third);
    EXPECT_EQ(editor.document().find(first)->z_order, -2);
    editor.undo();
    EXPECT_EQ(editor.hit_test(Point2(5, 0)), first);
    editor.redo();
    EXPECT_EQ(editor.hit_test(Point2(5, 0)), third);
}

TEST(EditorControllerTest, MultiSelectionZOrderIsOneUndoStep)
{
    EditorController editor;
    const ObjectId first = editor.add_rectangle(Point2(0, 0), Point2(2, 2));
    const ObjectId second = editor.add_rectangle(Point2(0, 0), Point2(2, 2));
    const ObjectId third = editor.add_rectangle(Point2(0, 0), Point2(2, 2));
    editor.select_only(first);
    editor.toggle_selection(second);
    const auto revision = editor.document().revision();
    editor.bring_selected_to_front();
    EXPECT_EQ(editor.document().revision(), revision + 1);
    EXPECT_EQ(editor.document().find(first)->z_order, -1);
    EXPECT_EQ(editor.document().find(second)->z_order, 0);
    EXPECT_EQ(editor.document().find(third)->z_order, -2);
    editor.undo();
    EXPECT_EQ(editor.document().find(first)->z_order, 0);
    EXPECT_EQ(editor.document().find(second)->z_order, 0);
    EXPECT_EQ(editor.document().find(third)->z_order, 0);
}

TEST(ToolControllerTest, BusEntryToolAddsOneUndoableEntity)
{
    EditorController editor;
    ToolController tools(editor);
    tools.bus_entry_action()->trigger();
    auto* action = tools.current_action();
    ASSERT_NE(action, nullptr);
    action->on_mouse_press(QPoint(), Point2(0, 0), Qt::LeftButton, {});
    action->on_mouse_press(QPoint(), Point2(2.54, 2.54), Qt::LeftButton, {});
    ASSERT_EQ(editor.document().size(), 1);
    EXPECT_TRUE(std::holds_alternative<BusEntry>(editor.document().objects().begin()->second.entity));
    editor.undo();
    EXPECT_TRUE(editor.document().empty());
}

int main(int argc, char** argv)
{
    QGuiApplication application(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
