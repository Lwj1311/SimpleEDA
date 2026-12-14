// 符号画布（CanvasMode::Symbol）取景测试：空文档按原点 ± 20 mm，非空按内容包围盒。

#include "canvas.h"
#include "editor_controller.h"
#include "tool_manager.h"

#include <gtest/gtest.h>

#include <QApplication>

namespace {

class SYMBOL_CANVAS : public CANVAS_SHOW {
public:
    using CANVAS_SHOW::CANVAS_SHOW;
};

} // namespace

TEST(CanvasSymbolModeTest, EmptyDocumentFramesOriginWithinTwentyMillimeters)
{
    EditorController editor;
    ToolController tools(editor);
    SYMBOL_CANVAS canvas(editor, tools, nullptr);
    canvas.resize(800, 600);
    canvas.set_canvas_mode(CanvasMode::Symbol);

    canvas.fit_content();

    const VIEWPORT_STATE_DATA state = canvas.viewport_state();
    const double width = state.viewPort.sizes().x();
    const double height = state.viewPort.sizes().y();
    // 空文档取 ±20 mm 见方（40 mm），再叠加 1.08 的留白；视口按宽高比补齐另一方向。
    EXPECT_GT(height, 40.0);
    EXPECT_LT(height, 46.0);
    EXPECT_NEAR(width / height, 800.0 / 600.0, 0.02);
    EXPECT_NEAR(state.viewPort.center().x(), 0.0, 1.0);
    EXPECT_NEAR(state.viewPort.center().y(), 0.0, 1.0);
}

TEST(CanvasSymbolModeTest, FitContentFramesShapes)
{
    EditorController editor;
    ToolController tools(editor);
    SYMBOL_CANVAS canvas(editor, tools, nullptr);
    canvas.resize(800, 600);
    canvas.set_canvas_mode(CanvasMode::Symbol);

    editor.add_rectangle(eda::core::Point2(100.0, 50.0), eda::core::Point2(110.0, 60.0));
    canvas.fit_content();

    const VIEWPORT_STATE_DATA state = canvas.viewport_state();
    EXPECT_NEAR(state.viewPort.center().x(), 105.0, 1.5);
    EXPECT_NEAR(state.viewPort.center().y(), 55.0, 1.5);
    // 图元 10x10 mm，留白后视口应明显小于空文档时的 40 mm 框。
    EXPECT_GT(state.viewPort.sizes().y(), 10.0);
    EXPECT_LT(state.viewPort.sizes().y(), 25.0);
}

TEST(CanvasSymbolModeTest, ModeSwitchKeepsSheetDefault)
{
    EditorController editor;
    ToolController tools(editor);
    SYMBOL_CANVAS canvas(editor, tools, nullptr);

    EXPECT_EQ(canvas.canvas_mode(), CanvasMode::Sheet);
    canvas.set_canvas_mode(CanvasMode::Symbol);
    EXPECT_EQ(canvas.canvas_mode(), CanvasMode::Symbol);
    canvas.set_canvas_mode(CanvasMode::Sheet);
    EXPECT_EQ(canvas.canvas_mode(), CanvasMode::Sheet);
}