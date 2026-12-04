#include <gtest/gtest.h>

#include "canvas.h"
#include "component_library.h"
#include "editor_controller.h"
#include "interactions/place_component_action.h"
#include "tool_manager.h"

#include <QApplication>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QPointF>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace {

// 暴露受保护的拖放处理函数，绕开 Qt 在未显示窗口上的拖放派发限制。
class TEST_CANVAS : public CANVAS_SHOW {
public:
    using CANVAS_SHOW::CANVAS_SHOW;
    using CANVAS_SHOW::dragEnterEvent;
    using CANVAS_SHOW::dragMoveEvent;
    using CANVAS_SHOW::dropEvent;
};

void prepare_canvas(TEST_CANVAS& canvas)
{
    // reset_view 固定缩放 5 px/mm 且世界原点位于画布中心。
    canvas.resize(800, 600);
    canvas.reset_view();
}

const eda::core::Component* find_component(const eda::core::Document& document)
{
    for (const auto& [id, object] : document.objects()) {
        (void)id;
        if (const auto* component = std::get_if<eda::core::Component>(&object.entity)) {
            return component;
        }
    }
    return nullptr;
}

std::vector<std::string> component_references(const eda::core::Document& document)
{
    std::vector<std::string> references;
    for (const auto& [id, object] : document.objects()) {
        (void)id;
        if (const auto* component = std::get_if<eda::core::Component>(&object.entity)) {
            references.push_back(component->reference);
        }
    }
    return references;
}

} // namespace

TEST(CanvasDragDropTest, DragEnterAcceptsComponentMimeOnly)
{
    EditorController editor;
    ToolController tools(editor);
    TEST_CANVAS canvas(editor, tools);
    prepare_canvas(canvas);

    const std::unique_ptr<QMimeData> component_mime(make_component_mime_data(0));
    QDragEnterEvent accept(QPoint(400, 300), Qt::CopyAction, component_mime.get(),
                           Qt::LeftButton, Qt::NoModifier);
    canvas.dragEnterEvent(&accept);
    EXPECT_TRUE(accept.isAccepted());

    QMimeData unknown;
    unknown.setText(QStringLiteral("not-a-component"));
    QDragEnterEvent reject(QPoint(400, 300), Qt::CopyAction, &unknown, Qt::LeftButton,
                           Qt::NoModifier);
    canvas.dragEnterEvent(&reject);
    EXPECT_FALSE(reject.isAccepted());
}

TEST(CanvasDragDropTest, DragMoveUsesSameAcceptanceRule)
{
    EditorController editor;
    ToolController tools(editor);
    TEST_CANVAS canvas(editor, tools);
    prepare_canvas(canvas);

    const std::unique_ptr<QMimeData> component_mime(make_component_mime_data(1));
    QDragMoveEvent accept(QPoint(400, 300), Qt::CopyAction, component_mime.get(),
                          Qt::LeftButton, Qt::NoModifier);
    canvas.dragMoveEvent(&accept);
    EXPECT_TRUE(accept.isAccepted());

    QMimeData unknown;
    unknown.setText(QStringLiteral("not-a-component"));
    QDragMoveEvent reject(QPoint(400, 300), Qt::CopyAction, &unknown, Qt::LeftButton,
                          Qt::NoModifier);
    canvas.dragMoveEvent(&reject);
    EXPECT_FALSE(reject.isAccepted());
}

TEST(CanvasDragDropTest, DropPlacesComponentAtWorldCoordinate)
{
    EditorController editor;
    ToolController tools(editor);
    TEST_CANVAS canvas(editor, tools);
    prepare_canvas(canvas);

    // 屏幕 (527, 300) → 世界 (25.4, 0)，正好落在 1.27mm 网格上。
    const std::unique_ptr<QMimeData> first(make_component_mime_data(0));
    QDropEvent first_drop(QPointF(527.0, 300.0), Qt::CopyAction, first.get(), Qt::LeftButton,
                          Qt::NoModifier);
    canvas.dropEvent(&first_drop);
    ASSERT_TRUE(first_drop.isAccepted());
    ASSERT_EQ(editor.document().size(), 3u);

    const auto* placed = find_component(editor.document());
    ASSERT_NE(placed, nullptr);
    EXPECT_EQ(placed->reference, "R1");
    EXPECT_DOUBLE_EQ(placed->position.x(), 25.4);
    EXPECT_DOUBLE_EQ(placed->position.y(), 0.0);
    // 落点后保持放置态，支持连续放置。
    ASSERT_NE(dynamic_cast<PLACE_COMPONENT_ACTION*>(tools.current_action()), nullptr);

    const std::unique_ptr<QMimeData> second(make_component_mime_data(0));
    QDropEvent second_drop(QPointF(400.0, 300.0), Qt::CopyAction, second.get(), Qt::LeftButton,
                           Qt::NoModifier);
    canvas.dropEvent(&second_drop);
    ASSERT_TRUE(second_drop.isAccepted());
    ASSERT_EQ(editor.document().size(), 6u);
    EXPECT_EQ(component_references(editor.document()),
              (std::vector<std::string>{"R1", "R2"}));
}

TEST(CanvasDragDropTest, DropFlipsScreenYAxisWhenConvertingToWorld)
{
    EditorController editor;
    ToolController tools(editor);
    TEST_CANVAS canvas(editor, tools);
    prepare_canvas(canvas);

    // 屏幕 (400, 250) → 屏幕系 y=350 → 世界 (0, 10) → 吸附到 1.27mm 网格 (0, 10.16)。
    const std::unique_ptr<QMimeData> mime(make_component_mime_data(0));
    QDropEvent drop(QPointF(400.0, 250.0), Qt::CopyAction, mime.get(), Qt::LeftButton,
                    Qt::NoModifier);
    canvas.dropEvent(&drop);
    ASSERT_TRUE(drop.isAccepted());

    const auto* placed = find_component(editor.document());
    ASSERT_NE(placed, nullptr);
    EXPECT_NEAR(placed->position.x(), 0.0, 1e-9);
    EXPECT_NEAR(placed->position.y(), 10.16, 1e-9);
}

TEST(CanvasDragDropTest, DropRoutesTemplateIndexToPlacedComponent)
{
    EditorController editor;
    ToolController tools(editor);
    TEST_CANVAS canvas(editor, tools);
    prepare_canvas(canvas);

    // 下标 2 为芯片模板：1 个器件 + 3 个引脚。
    const std::unique_ptr<QMimeData> mime(make_component_mime_data(2));
    QDropEvent drop(QPointF(400.0, 300.0), Qt::CopyAction, mime.get(), Qt::LeftButton,
                    Qt::NoModifier);
    canvas.dropEvent(&drop);
    ASSERT_TRUE(drop.isAccepted());
    ASSERT_EQ(editor.document().size(), 4u);

    const auto* placed = find_component(editor.document());
    ASSERT_NE(placed, nullptr);
    EXPECT_EQ(placed->reference, "U1");
    EXPECT_EQ(placed->value, "LM358");

    eda::core::ObjectId component_id;
    for (const auto& [id, object] : editor.document().objects()) {
        if (std::holds_alternative<eda::core::Component>(object.entity)) {
            component_id = id;
            break;
        }
    }
    ASSERT_TRUE(component_id);
    EXPECT_EQ(editor.document().children_of(component_id).size(), 3u);
}

TEST(CanvasDragDropTest, DropIgnoresInvalidPayloadWithoutChangingDocument)
{
    EditorController editor;
    ToolController tools(editor);
    TEST_CANVAS canvas(editor, tools);
    prepare_canvas(canvas);

    QMimeData unknown;
    unknown.setText(QStringLiteral("not-a-component"));
    QDropEvent unknown_drop(QPointF(400.0, 300.0), Qt::CopyAction, &unknown, Qt::LeftButton,
                            Qt::NoModifier);
    canvas.dropEvent(&unknown_drop);
    EXPECT_FALSE(unknown_drop.isAccepted());

    // MIME 格式正确但下标越界，同样必须拒绝。
    const std::unique_ptr<QMimeData> out_of_range(make_component_mime_data(99));
    QDropEvent out_of_range_drop(QPointF(400.0, 300.0), Qt::CopyAction, out_of_range.get(),
                                 Qt::LeftButton, Qt::NoModifier);
    canvas.dropEvent(&out_of_range_drop);
    EXPECT_FALSE(out_of_range_drop.isAccepted());

    // 载荷不是数字时解析失败，同样必须拒绝。
    QMimeData malformed;
    malformed.setData(component_mime_type(), QByteArrayLiteral("abc"));
    QDropEvent malformed_drop(QPointF(400.0, 300.0), Qt::CopyAction, &malformed, Qt::LeftButton,
                              Qt::NoModifier);
    canvas.dropEvent(&malformed_drop);
    EXPECT_FALSE(malformed_drop.isAccepted());

    EXPECT_TRUE(editor.document().empty());
    EXPECT_EQ(editor.document().revision(), 0u);
}

int main(int argc, char** argv)
{
    QApplication application(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
