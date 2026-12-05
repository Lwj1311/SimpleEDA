#include <gtest/gtest.h>

#include "core/object.h"
#include "editor_controller.h"
#include "interactions/select_action.h"
#include "tool_manager.h"

#include <QGuiApplication>
#include <QKeyEvent>
#include <QPoint>
#include <variant>
#include <vector>

namespace {

using eda::core::Component;
using eda::core::ObjectId;
using eda::core::Pin;
using eda::core::Point2;

// 构造选择工具并放好测试器件；工具在当前 action 中已就绪。
struct SelectFixture {
    EditorController editor;
    ToolController tools{editor};
    SELECT_ACTION* action = nullptr;

    SelectFixture()
    {
        action = dynamic_cast<SELECT_ACTION*>(tools.current_action());
    }

    ObjectId place_resistor(const Point2& world)
    {
        tools.place_component_at(0, world);
        // 放置后工具切到放置态，重新回到选择工具。
        tools.activate_select();
        action = dynamic_cast<SELECT_ACTION*>(tools.current_action());
        return last_component_id();
    }

    ObjectId last_component_id() const
    {
        ObjectId result;
        for (const auto& [id, object] : editor.document().objects()) {
            if (std::holds_alternative<Component>(object.entity)) {
                result = id;
            }
        }
        return result;
    }

    const Component* component(ObjectId id) const
    {
        const auto* object = editor.document().find(id);
        return object ? std::get_if<Component>(&object->entity) : nullptr;
    }

    // 点击：按下与抬起在同一世界点。
    void click(const Point2& world, Qt::KeyboardModifiers modifiers = {})
    {
        action->on_mouse_press(QPoint(0, 0), world, Qt::LeftButton, modifiers);
        action->on_mouse_release(QPoint(0, 0), world, Qt::LeftButton, modifiers);
    }

    // 拖动：屏幕位移超过拖动阈值，落点由 world 决定。
    void drag(const Point2& from, const Point2& to,
              Qt::KeyboardModifiers modifiers = {})
    {
        action->on_mouse_press(QPoint(0, 0), from, Qt::LeftButton, modifiers);
        action->on_mouse_move(QPoint(50, 0), to, modifiers);
        action->on_mouse_release(QPoint(50, 0), to, Qt::LeftButton, modifiers);
    }

    bool selected_contains(ObjectId id) const { return editor.is_selected(id); }
};

} // namespace

TEST(SelectActionTest, ClickSelectsHitComponent)
{
    SelectFixture fixture;
    ASSERT_NE(fixture.action, nullptr);
    const ObjectId component = fixture.place_resistor(Point2(0.0, 0.0));
    ASSERT_TRUE(component);

    // 器件本体中心命中，点击后只选中该器件。
    fixture.click(Point2(0.0, 0.0));
    const auto selected = fixture.editor.selected_ids();
    ASSERT_EQ(selected.size(), 1u);
    EXPECT_EQ(selected.front(), component);
}

TEST(SelectActionTest, ClickEmptySpaceClearsSelection)
{
    SelectFixture fixture;
    ASSERT_NE(fixture.action, nullptr);
    fixture.place_resistor(Point2(0.0, 0.0));
    fixture.editor.select_all();
    ASSERT_EQ(fixture.editor.selected_ids().size(), 3u);

    fixture.click(Point2(100.0, 100.0));
    EXPECT_TRUE(fixture.editor.selected_ids().empty());
}

TEST(SelectActionTest, CtrlClickTogglesSelection)
{
    SelectFixture fixture;
    ASSERT_NE(fixture.action, nullptr);
    const ObjectId component = fixture.place_resistor(Point2(0.0, 0.0));
    ASSERT_TRUE(component);

    fixture.editor.select_only(component);
    fixture.click(Point2(0.0, 0.0), Qt::ControlModifier);
    EXPECT_FALSE(fixture.selected_contains(component));

    fixture.click(Point2(0.0, 0.0), Qt::ControlModifier);
    EXPECT_TRUE(fixture.selected_contains(component));
}

TEST(SelectActionTest, SmallDragOnEmptySpaceClearsSelection)
{
    SelectFixture fixture;
    ASSERT_NE(fixture.action, nullptr);
    fixture.place_resistor(Point2(0.0, 0.0));
    fixture.editor.select_all();
    ASSERT_FALSE(fixture.editor.selected_ids().empty());

    // 未超过拖动阈值的框选视为空白点击，清空选择。
    fixture.action->on_mouse_press(QPoint(0, 0), Point2(100.0, 100.0), Qt::LeftButton, {});
    fixture.action->on_mouse_release(QPoint(1, 1), Point2(101.0, 101.0), Qt::LeftButton, {});
    EXPECT_TRUE(fixture.editor.selected_ids().empty());
}

TEST(SelectActionTest, DragMovesComponentAndPinsTogether)
{
    SelectFixture fixture;
    ASSERT_NE(fixture.action, nullptr);
    const ObjectId component = fixture.place_resistor(Point2(0.0, 0.0));
    ASSERT_TRUE(component);
    const std::uint64_t revision = fixture.editor.document().revision();

    // 从器件本体拖动 (10, 5)：按住 Alt 自由拖动，器件与其引脚同步位移，一次事务。
    fixture.drag(Point2(0.0, 0.0), Point2(10.0, 5.0), Qt::AltModifier);

    const auto* moved = fixture.component(component);
    ASSERT_NE(moved, nullptr);
    EXPECT_DOUBLE_EQ(moved->position.x(), 10.0);
    EXPECT_DOUBLE_EQ(moved->position.y(), 5.0);
    EXPECT_EQ(fixture.editor.document().revision(), revision + 1);

    // 引脚没有变成游离对象，且相对位置保持。
    const auto children = fixture.editor.document().children_of(component);
    ASSERT_EQ(children.size(), 2u);
    for (const auto id : children) {
        const auto* object = fixture.editor.document().find(id);
        ASSERT_NE(object, nullptr);
        const auto* pin = std::get_if<Pin>(&object->entity);
        ASSERT_NE(pin, nullptr);
        EXPECT_EQ(pin->parent_id, component);
        EXPECT_NEAR(pin->position.y(), 5.0, 1e-9);
    }
}

TEST(SelectActionTest, DragPinRedirectsMoveToParentComponent)
{
    SelectFixture fixture;
    ASSERT_NE(fixture.action, nullptr);
    const ObjectId component = fixture.place_resistor(Point2(0.0, 0.0));
    ASSERT_TRUE(component);

    // 引脚位于 (5.08, 0)；按住它自由拖动应移动其所属器件，而不是游离引脚。
    fixture.drag(Point2(5.08, 0.0), Point2(5.08, 8.0), Qt::AltModifier);

    const auto* moved = fixture.component(component);
    ASSERT_NE(moved, nullptr);
    EXPECT_NEAR(moved->position.x(), 0.0, 1e-9);
    EXPECT_NEAR(moved->position.y(), 8.0, 1e-9);
    EXPECT_EQ(fixture.editor.document().children_of(component).size(), 2u);
}

TEST(SelectActionTest, BoxSelectPicksIntersectingComponentOnly)
{
    SelectFixture fixture;
    ASSERT_NE(fixture.action, nullptr);
    const ObjectId first = fixture.place_resistor(Point2(0.0, 0.0));
    const ObjectId second = fixture.place_resistor(Point2(40.0, 0.0));
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);

    // 从空白 (-10,-10) 拖出框到 (10,10)：只覆盖第一个器件及其引脚。
    fixture.action->on_mouse_press(QPoint(0, 0), Point2(-10.0, -10.0), Qt::LeftButton, {});
    fixture.action->on_mouse_move(QPoint(50, 0), Point2(10.0, 10.0), {});
    fixture.action->on_mouse_release(QPoint(50, 0), Point2(10.0, 10.0), Qt::LeftButton, {});

    const auto selected = fixture.editor.selected_ids();
    ASSERT_EQ(selected.size(), 3u); // 器件 + 两个引脚
    EXPECT_TRUE(fixture.selected_contains(first));
    EXPECT_FALSE(fixture.selected_contains(second));
}

TEST(SelectActionTest, PreviewShowsBoxThenTranslatedEntities)
{
    SelectFixture fixture;
    ASSERT_NE(fixture.action, nullptr);
    const ObjectId component = fixture.place_resistor(Point2(0.0, 0.0));
    ASSERT_TRUE(component);

    // 框选阶段预览一个矩形。
    fixture.action->on_mouse_press(QPoint(0, 0), Point2(-10.0, -10.0), Qt::LeftButton, {});
    fixture.action->on_mouse_move(QPoint(50, 0), Point2(10.0, 10.0), {});
    const auto box_preview = fixture.action->preview();
    ASSERT_EQ(box_preview.size(), 1u);
    EXPECT_TRUE(std::holds_alternative<eda::core::Rectangle>(box_preview.front().data));
    fixture.action->on_mouse_release(QPoint(50, 0), Point2(10.0, 10.0), Qt::LeftButton, {});

    // 拖动阶段预览器件与其引脚的平移副本。
    fixture.action->on_mouse_press(QPoint(0, 0), Point2(0.0, 0.0), Qt::LeftButton, {});
    fixture.action->on_mouse_move(QPoint(50, 0), Point2(5.0, 0.0), {});
    const auto drag_preview = fixture.action->preview();
    EXPECT_EQ(drag_preview.size(), 3u); // 器件 + 两个引脚
    fixture.action->on_mouse_release(QPoint(50, 0), Point2(5.0, 0.0), Qt::LeftButton, {});
}

TEST(SelectActionTest, KeyboardShortcutsClearDeleteAndSelectAll)
{
    SelectFixture fixture;
    ASSERT_NE(fixture.action, nullptr);
    fixture.place_resistor(Point2(0.0, 0.0));

    // Ctrl+A 全选。
    QKeyEvent select_all(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier);
    fixture.action->on_key_press(select_all);
    EXPECT_EQ(fixture.editor.selected_ids().size(), 3u);
    EXPECT_TRUE(select_all.isAccepted());

    // Delete 删除选中，级联移除引脚。
    QKeyEvent del(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
    fixture.action->on_key_press(del);
    EXPECT_TRUE(fixture.editor.document().empty());
    EXPECT_TRUE(del.isAccepted());

    // Esc 在空闲态清空选择（此时已无对象，仍应接受事件且不崩溃）。
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    fixture.action->on_key_press(escape);
    EXPECT_TRUE(escape.isAccepted());
    EXPECT_TRUE(fixture.editor.selected_ids().empty());
}
