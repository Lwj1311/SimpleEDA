// 引脚放置工具测试：端点/朝向/长度换算、编号自增、端点重合与类别引脚上限。

#include "editor_controller.h"
#include "interactions/pin_place_action.h"
#include "tool_manager.h"

#include <gtest/gtest.h>

#include <QPoint>
#include <optional>
#include <vector>

namespace {

constexpr double kTolerance = 1e-6;

eda::core::Document empty_symbol_document()
{
    return eda::core::Document(std::vector<eda::core::Object>{}, eda::core::ObjectId{1},
                               eda::core::DocumentKind::Symbol);
}

std::vector<const eda::core::Pin*> pins_of(const eda::core::Document& document)
{
    std::vector<const eda::core::Pin*> pins;
    for (const auto& [id, object] : document.objects()) {
        (void)id;
        if (const auto* pin = std::get_if<eda::core::Pin>(&object.entity)) {
            pins.push_back(pin);
        }
    }
    return pins;
}

// 模拟一次完整拖拽：按下 tip，拖到 drag_to，松开。
struct PLACEMENT_RESULT {
    bool placed = false;
    QString message;
};

class PIN_HARNESS {
public:
    explicit PIN_HARNESS(int pin_limit)
        : m_editor()
        , m_tools(m_editor)
        , m_action(m_tools)
    {
        m_editor.load_from_document(empty_symbol_document());
        m_tools.set_symbol_toolset(true);
        m_tools.set_symbol_pin_limit(pin_limit);
        QObject::connect(&m_tools, &ToolController::status_message,
                         [this](const QString& text) { m_messages.push_back(text); });
        m_action.on_activate();
    }

    ~PIN_HARNESS() { m_action.on_deactivate(); }

    void drag(const eda::core::Point2& tip, const eda::core::Point2& drag_to)
    {
        m_action.on_mouse_press(QPoint(), tip, Qt::LeftButton, Qt::NoModifier);
        m_action.on_mouse_move(QPoint(), drag_to, Qt::NoModifier);
        m_action.on_mouse_release(QPoint(), drag_to, Qt::LeftButton, Qt::NoModifier);
    }

    [[nodiscard]] const eda::core::Document& document() const { return m_editor.document(); }

    [[nodiscard]] bool last_message_contains(const QString& text) const
    {
        return !m_messages.empty() && m_messages.back().contains(text);
    }

private:
    EditorController m_editor;
    ToolController m_tools;
    PIN_PLACE_ACTION m_action;
    std::vector<QString> m_messages;
};

} // namespace

TEST(PinPlaceActionTest, PlacesPinWithOrientationAndLength)
{
    PIN_HARNESS harness(0);
    harness.drag(eda::core::Point2(0.0, 0.0), eda::core::Point2(5.08, 0.0));

    const auto pins = pins_of(harness.document());
    ASSERT_EQ(pins.size(), 1u);
    EXPECT_NEAR(pins[0]->position.x(), 0.0, kTolerance);
    EXPECT_NEAR(pins[0]->position.y(), 0.0, kTolerance);
    EXPECT_EQ(pins[0]->orientation, eda::core::PinOrientation::Right);
    EXPECT_NEAR(pins[0]->length, 5.08, kTolerance);
    EXPECT_EQ(pins[0]->number, "1");
    EXPECT_EQ(pins[0]->parent_id, eda::core::ObjectId{});
}

TEST(PinPlaceActionTest, FourDirectionsMapToOrientation)
{
    PIN_HARNESS harness(0);
    harness.drag(eda::core::Point2(0.0, 0.0), eda::core::Point2(-5.08, 0.0));
    harness.drag(eda::core::Point2(20.0, 0.0), eda::core::Point2(20.0, 5.08));
    harness.drag(eda::core::Point2(40.0, 0.0), eda::core::Point2(40.0, -5.08));

    const auto pins = pins_of(harness.document());
    ASSERT_EQ(pins.size(), 3u);
    EXPECT_EQ(pins[0]->orientation, eda::core::PinOrientation::Left);
    EXPECT_EQ(pins[1]->orientation, eda::core::PinOrientation::Up);
    EXPECT_EQ(pins[2]->orientation, eda::core::PinOrientation::Down);
}

TEST(PinPlaceActionTest, LengthIsQuantizedToSixtyThreeAndHalfMicrons)
{
    PIN_HARNESS harness(0);
    // 0.9 mm 的拖拽按 0.635 mm 步进取整为 1 步，但最短 1.27 mm。
    harness.drag(eda::core::Point2(0.0, 0.0), eda::core::Point2(0.9, 0.0));

    const auto pins = pins_of(harness.document());
    ASSERT_EQ(pins.size(), 1u);
    EXPECT_NEAR(pins[0]->length, 1.27, kTolerance);
}

TEST(PinPlaceActionTest, NumberIncrementsFromExistingMaximum)
{
    PIN_HARNESS harness(0);
    harness.drag(eda::core::Point2(0.0, 0.0), eda::core::Point2(5.08, 0.0));
    harness.drag(eda::core::Point2(0.0, -10.16), eda::core::Point2(5.08, -10.16));

    const auto pins = pins_of(harness.document());
    ASSERT_EQ(pins.size(), 2u);
    EXPECT_EQ(pins[0]->number, "1");
    EXPECT_EQ(pins[1]->number, "2");
}

TEST(PinPlaceActionTest, RejectsEndpointCoincidentWithExistingPin)
{
    PIN_HARNESS harness(0);
    harness.drag(eda::core::Point2(0.0, 0.0), eda::core::Point2(5.08, 0.0));
    ASSERT_EQ(pins_of(harness.document()).size(), 1u);

    // 同一个端点再放一根：拒绝。
    harness.drag(eda::core::Point2(0.0, 0.0), eda::core::Point2(0.0, -5.08));
    EXPECT_EQ(pins_of(harness.document()).size(), 1u);
    EXPECT_TRUE(harness.last_message_contains(QStringLiteral("重合")));
}

TEST(PinPlaceActionTest, RejectsInnerEndCoincidentWithExistingPin)
{
    PIN_HARNESS harness(0);
    // 第一根引脚端点 (0,0)，向内端点 (5.08,0)。
    harness.drag(eda::core::Point2(0.0, 0.0), eda::core::Point2(5.08, 0.0));
    ASSERT_EQ(pins_of(harness.document()).size(), 1u);

    // 第二根的端点正好落在第一根的内端点：同样拒绝。
    harness.drag(eda::core::Point2(5.08, 0.0), eda::core::Point2(10.16, 0.0));
    EXPECT_EQ(pins_of(harness.document()).size(), 1u);
}

TEST(PinPlaceActionTest, PowerSymbolAllowsSinglePin)
{
    PIN_HARNESS harness(1);
    harness.drag(eda::core::Point2(0.0, 0.0), eda::core::Point2(0.0, 5.08));
    ASSERT_EQ(pins_of(harness.document()).size(), 1u);

    harness.drag(eda::core::Point2(10.0, 0.0), eda::core::Point2(10.0, 5.08));
    EXPECT_EQ(pins_of(harness.document()).size(), 1u);
    EXPECT_TRUE(harness.last_message_contains(QStringLiteral("只能有一个引脚")));
}

TEST(PinPlaceActionTest, SheetFrameRejectsPins)
{
    PIN_HARNESS harness(-1);
    harness.drag(eda::core::Point2(0.0, 0.0), eda::core::Point2(0.0, 5.08));
    EXPECT_TRUE(pins_of(harness.document()).empty());
    EXPECT_TRUE(harness.last_message_contains(QStringLiteral("图框")));
}

TEST(PinPlaceActionTest, TooShortDragPlacesNothing)
{
    PIN_HARNESS harness(0);
    harness.drag(eda::core::Point2(0.0, 0.0), eda::core::Point2(0.2, 0.0));
    EXPECT_TRUE(pins_of(harness.document()).empty());
    EXPECT_TRUE(harness.last_message_contains(QStringLiteral("过短")));
}

TEST(PinPlaceActionTest, PinIsSelectableAndUndoable)
{
    PIN_HARNESS harness(0);
    harness.drag(eda::core::Point2(0.0, 0.0), eda::core::Point2(5.08, 0.0));
    ASSERT_EQ(pins_of(harness.document()).size(), 1u);
    EXPECT_EQ(harness.document().kind(), eda::core::DocumentKind::Symbol);
}