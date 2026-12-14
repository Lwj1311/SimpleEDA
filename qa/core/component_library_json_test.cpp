#include <gtest/gtest.h>

#include "core/io/component_library_json.h"

#include <filesystem>
#include <string>
#include <vector>

using namespace eda::core;

namespace {

LibrarySymbol make_resistor()
{
    LibrarySymbol symbol;
    symbol.symbol_id = "builtin.resistor";
    symbol.name = "电阻";
    symbol.category = "基础";
    symbol.icon = ":/icon/resistor.svg";
    symbol.reference_prefix = "R";
    symbol.value = "10k";
    symbol.footprint = "0603";
    symbol.body = {StyledShape{Rectangle{Point2(-2.54, -1.27), Vector2(5.08, 2.54)}, {}}};

    Pin first;
    first.position = Point2(-5.08, 0.0);
    first.number = "1";
    first.name = "A";
    first.electrical_type = PinElectricalType::Passive;
    first.orientation = PinOrientation::Right;
    first.length = 2.54;

    Pin second;
    second.position = Point2(5.08, 0.0);
    second.number = "2";
    second.name = "B";
    second.electrical_type = PinElectricalType::Input;
    second.orientation = PinOrientation::Left;
    second.length = 1.27;

    symbol.pins = {first, second};
    return symbol;
}

LibrarySymbol make_chip()
{
    LibrarySymbol symbol;
    symbol.symbol_id = "builtin.chip";
    symbol.name = "芯片";
    symbol.category = "芯片";
    symbol.reference_prefix = "U";
    symbol.manufacturer_part_number = "LM358DR";
    symbol.body = {
        StyledShape{Rectangle{Point2(-5.08, -3.81), Vector2(10.16, 7.62)}, {}},
        StyledShape{Line{Point2(-5.08, 0.0), Point2(5.08, 0.0)}, {}},
        StyledShape{Point{Point2(0.0, 0.0)}, {}},
    };

    Pin pin;
    pin.position = Point2(-7.62, 2.54);
    pin.number = "1";
    pin.electrical_type = PinElectricalType::Power;
    pin.orientation = PinOrientation::Down;
    pin.length = 2.5;
    symbol.pins = {pin};
    return symbol;
}

} // namespace

TEST(ComponentLibraryJsonTest, RoundTripKeepsFieldsGeometryAndPins)
{
    const std::vector<LibrarySymbol> symbols = {make_resistor(), make_chip()};
    const std::vector<LibrarySymbol> reparsed = from_library_json(to_library_json(symbols));
    ASSERT_EQ(reparsed.size(), 2u);

    const LibrarySymbol& resistor = reparsed[0];
    EXPECT_EQ(resistor.symbol_id, "builtin.resistor");
    EXPECT_EQ(resistor.name, "电阻");
    EXPECT_EQ(resistor.category, "基础");
    EXPECT_EQ(resistor.icon, ":/icon/resistor.svg");
    EXPECT_EQ(resistor.reference_prefix, "R");
    EXPECT_EQ(resistor.value, "10k");
    EXPECT_EQ(resistor.footprint, "0603");
    ASSERT_EQ(resistor.body.size(), 1u);
    EXPECT_TRUE(std::holds_alternative<Rectangle>(resistor.body[0].shape));
    ASSERT_EQ(resistor.body[0].style.stroke_color, Style{}.stroke_color);
    ASSERT_EQ(resistor.pins.size(), 2u);
    EXPECT_EQ(resistor.pins[0].number, "1");
    EXPECT_EQ(resistor.pins[0].name, "A");
    EXPECT_EQ(resistor.pins[0].electrical_type, PinElectricalType::Passive);
    EXPECT_EQ(resistor.pins[1].electrical_type, PinElectricalType::Input);
    EXPECT_EQ(resistor.pins[1].orientation, PinOrientation::Left);
    EXPECT_DOUBLE_EQ(resistor.pins[1].length, 1.27);
    // 库里的引脚不带父对象，导入后保持 0，由放置流程重新分配。
    EXPECT_FALSE(static_cast<bool>(resistor.pins[0].parent_id));

    const LibrarySymbol& chip = reparsed[1];
    ASSERT_EQ(chip.body.size(), 3u);
    EXPECT_TRUE(std::holds_alternative<Point>(chip.body[2].shape));
    EXPECT_EQ(chip.manufacturer_part_number, "LM358DR");
}

TEST(ComponentLibraryJsonTest, PointsAreWrittenAsObjects)
{
    const std::string text = to_library_json({make_resistor()});
    EXPECT_NE(text.find("\"x\": -2.54"), std::string::npos);
    // 旧的 [x, y] 数组写法不再出现。
    EXPECT_EQ(text.find("\"position\": ["), std::string::npos);
}

TEST(ComponentLibraryJsonTest, InvalidDocumentsAreRejected)
{
    const std::vector<std::string> invalid = {
        "not json",
        R"({"format_version": 2, "symbols": []})",
        R"({"format": "other", "format_version": 2, "symbols": []})",
        // v1 的数组点格式不再兼容。
        R"({"format": "simpleeda-component-library", "format_version": 1, "symbols": []})",
        R"({"format": "simpleeda-component-library", "format_version": 2, "symbols": []})",
        R"({"format": "simpleeda-component-library", "format_version": 2, "symbols": {}})",
        R"({"format": "simpleeda-component-library", "format_version": 2,
            "symbols": [{"name": "  "}]})",
        R"({"format": "simpleeda-component-library", "format_version": 2,
            "symbols": [{"name": "A", "body": [{"type": "hexagon", "center": {"x": 0, "y": 0},
                          "radius": 1.0}]}]})",
        R"({"format": "simpleeda-component-library", "format_version": 2,
            "symbols": [{"name": "A", "body": {}}]})",
        R"({"format": "simpleeda-component-library", "format_version": 2,
            "symbols": [{"name": "A", "pins": [{"position": {"x": 0, "y": 0}, "number": "1",
                          "name": "", "electrical_type": "input"}]}]})",
        R"({"format": "simpleeda-component-library", "format_version": 2,
            "symbols": [{"name": "A", "pins": [{"position": {"x": 0, "y": 0}, "number": "1",
                          "name": "", "electrical_type": "bogus", "orientation": "right",
                          "length": 2.5}]}]})",
    };

    for (const auto& text : invalid) {
        EXPECT_THROW((void)from_library_json(text), ComponentLibraryJsonError) << text;
    }
}

TEST(ComponentLibraryJsonTest, ArcAndSplineKeepPerShapeStyle)
{
    LibrarySymbol symbol;
    symbol.symbol_id = "imported.curve";
    symbol.name = "曲线";
    symbol.body = {
        StyledShape{Arc{Point2(0.0, 0.0), 2.0, 0.0, 180.0},
                    Style{0xFF112233u, 0u, 1.5}},
        StyledShape{Spline{{{0.0, 0.0}, {1.0, 2.0}, {2.0, 0.0}}},
                    Style{0xFF445566u, 0u, 0.75}},
    };

    const auto reparsed = from_library_json(to_library_json({symbol}));
    ASSERT_EQ(reparsed.size(), 1u);
    ASSERT_EQ(reparsed[0].body.size(), 2u);
    EXPECT_TRUE(std::holds_alternative<Arc>(reparsed[0].body[0].shape));
    EXPECT_TRUE(std::holds_alternative<Spline>(reparsed[0].body[1].shape));
    EXPECT_EQ(reparsed[0].body[0].style.stroke_color, 0xFF112233u);
    EXPECT_DOUBLE_EQ(reparsed[0].body[0].style.line_width, 1.5);
    EXPECT_EQ(reparsed[0].body[1].style.stroke_color, 0xFF445566u);
    EXPECT_DOUBLE_EQ(reparsed[0].body[1].style.line_width, 0.75);
}

TEST(ComponentLibraryJsonTest, OptionalFieldsFallBackToDefaults)
{
    const auto symbols = from_library_json(R"({
      "format": "simpleeda-component-library",
      "format_version": 2,
      "symbols": [{"name": " RES "}]
    })");
    ASSERT_EQ(symbols.size(), 1u);
    // 名称去掉首尾空白；缺省 ID 由名称推导，缺省位号前缀为 U。
    EXPECT_EQ(symbols[0].name, "RES");
    EXPECT_EQ(symbols[0].symbol_id, "imported.RES");
    EXPECT_EQ(symbols[0].reference_prefix, "U");
    EXPECT_TRUE(symbols[0].body.empty());
    EXPECT_TRUE(symbols[0].pins.empty());
}

TEST(ComponentLibraryJsonTest, FileRoundTripAndMissingFile)
{
    const auto path = std::filesystem::temp_directory_path() / "simpleeda_library_json_test.json";
    save_library_json({make_resistor()}, path);
    ASSERT_TRUE(std::filesystem::exists(path));

    const auto loaded = load_library_json(path);
    ASSERT_EQ(loaded.size(), 1u);
    EXPECT_EQ(loaded[0].symbol_id, "builtin.resistor");

    std::error_code error;
    std::filesystem::remove(path, error);

    EXPECT_THROW((void)load_library_json(path), ComponentLibraryJsonError);
    const auto unwritable =
        std::filesystem::temp_directory_path() / "simpleeda_missing_dir" / "lib.json";
    EXPECT_THROW(save_library_json({make_resistor()}, unwritable), ComponentLibraryJsonError);
}
