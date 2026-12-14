#include "core/document.h"
#include "core/io/symbol_library_json.h"
#include "core/symbol_library.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

namespace {

using namespace eda::core;

SymbolPin make_pin(double x, double y, std::string number, PinElectricalType type,
                   PinOrientation orientation = PinOrientation::Right, double length = 2.54)
{
    SymbolPin pin;
    pin.position = Point2(x, y);
    pin.number = std::move(number);
    pin.name = pin.number;
    pin.electrical_type = type;
    pin.orientation = orientation;
    pin.length = length;
    return pin;
}

SymbolDefinition make_part()
{
    SymbolDefinition symbol;
    symbol.symbol_class = SymbolClass::Part;
    symbol.symbol_id = "builtin.dual_opamp";
    symbol.name = "Dual OpAmp";
    symbol.category = "运算放大器";
    symbol.reference_prefix = "U";
    symbol.unit_kind = UnitKind::Homogeneous;
    symbol.suffix_style = SectionSuffixStyle::Number;
    symbol.value = "LM358";
    symbol.footprint = "SOIC-8";

    SymbolSection first;
    first.name = "1";
    first.body.push_back(StyledShape{
        Polyline{{{-5.08, 5.08}, {5.08, 0.0}, {-5.08, -5.08}}, false},
        Style{0xFF204080u, 0u, 0.2}});
    first.pins.push_back(make_pin(-7.62, 2.54, "3", PinElectricalType::Input));
    first.pins.push_back(make_pin(7.62, 0.0, "1", PinElectricalType::Output,
                                  PinOrientation::Left));

    SymbolSection second = first;
    second.name = "2";
    second.pins[0].number = "5";
    second.pins[1].number = "7";

    symbol.sections = {first, second};
    return symbol;
}

SymbolDefinition make_power()
{
    SymbolDefinition symbol;
    symbol.symbol_class = SymbolClass::Power;
    symbol.symbol_id = "builtin.vcc";
    symbol.name = "VCC";
    symbol.value = "VCC";

    SymbolSection section;
    section.body.push_back(
        StyledShape{Polyline{{{0.0, 0.0}, {0.0, 2.54}}, false}, Style{}});
    section.pins.push_back(make_pin(0.0, 0.0, "1", PinElectricalType::Power,
                                    PinOrientation::Down, 0.0));
    symbol.sections = {section};
    return symbol;
}

SymbolDefinition make_port()
{
    SymbolDefinition symbol;
    symbol.symbol_class = SymbolClass::Port;
    symbol.symbol_id = "builtin.port_in";
    symbol.name = "Input Port";
    symbol.port_direction = PortDirection::Input;

    SymbolSection section;
    section.body.push_back(
        StyledShape{Rectangle{Point2(0.0, 0.0), Vector2(7.0, 5.0)}, Style{}});
    section.pins.push_back(make_pin(0.0, 0.0, "1", PinElectricalType::Passive,
                                    PinOrientation::Left, 0.0));
    symbol.sections = {section};
    return symbol;
}

SymbolDefinition make_sheet_frame()
{
    SymbolDefinition symbol;
    symbol.symbol_class = SymbolClass::SheetFrame;
    symbol.symbol_id = "builtin.sheet_block";
    symbol.name = "Sheet Block";
    symbol.frame_entries = {
        FrameEntry{"CLK", PortDirection::Input, FrameEdge::Left, 5.0},
        FrameEntry{"DOUT", PortDirection::Output, FrameEdge::Right, 8.0},
    };

    SymbolSection section;
    section.body.push_back(
        StyledShape{Rectangle{Point2(0.0, 0.0), Vector2(40.0, 25.0)}, Style{}});
    symbol.sections = {section};
    return symbol;
}

TEST(SymbolLibraryTest, FourClassesRoundTripThroughJson)
{
    SymbolLibrary library;
    library.symbols = {make_part(), make_power(), make_port(), make_sheet_frame()};

    const SymbolLibrary reparsed = from_symbol_library_json(to_symbol_library_json(library));
    ASSERT_EQ(reparsed.symbols.size(), 4u);

    const SymbolDefinition& part = reparsed.symbols[0];
    EXPECT_EQ(part.symbol_class, SymbolClass::Part);
    EXPECT_EQ(part.symbol_id, "builtin.dual_opamp");
    EXPECT_EQ(part.unit_kind, UnitKind::Homogeneous);
    EXPECT_EQ(part.suffix_style, SectionSuffixStyle::Number);
    ASSERT_EQ(part.sections.size(), 2u);
    EXPECT_EQ(part.sections[1].name, "2");
    EXPECT_EQ(part.sections[1].pins[0].number, "5");
    ASSERT_EQ(part.sections[0].body.size(), 1u);
    EXPECT_EQ(part.sections[0].body[0].style.stroke_color, 0xFF204080u);

    const SymbolDefinition& power = reparsed.symbols[1];
    EXPECT_EQ(power.symbol_class, SymbolClass::Power);
    EXPECT_EQ(power.value, "VCC");
    ASSERT_EQ(power.sections.size(), 1u);
    ASSERT_EQ(power.sections[0].pins.size(), 1u);
    EXPECT_EQ(power.sections[0].pins[0].electrical_type, PinElectricalType::Power);
    EXPECT_DOUBLE_EQ(power.sections[0].pins[0].length, 0.0);

    const SymbolDefinition& port = reparsed.symbols[2];
    EXPECT_EQ(port.symbol_class, SymbolClass::Port);
    EXPECT_EQ(port.port_direction, PortDirection::Input);

    const SymbolDefinition& frame = reparsed.symbols[3];
    EXPECT_EQ(frame.symbol_class, SymbolClass::SheetFrame);
    ASSERT_EQ(frame.frame_entries.size(), 2u);
    EXPECT_EQ(frame.frame_entries[1].edge, FrameEdge::Right);
    EXPECT_DOUBLE_EQ(frame.frame_entries[1].offset, 8.0);
}

TEST(SymbolLibraryTest, MissingClassDefaultsToPart)
{
    const SymbolLibrary library = from_symbol_library_json(R"({
      "format": "simpleeda-symbol-library",
      "format_version": 1,
      "symbols": [{
        "symbol_id": "imported.res",
        "name": "RES",
        "sections": [{"name": "A", "body": [], "pins": []}]
      }]
    })");

    ASSERT_EQ(library.symbols.size(), 1u);
    EXPECT_EQ(library.symbols[0].symbol_class, SymbolClass::Part);
    EXPECT_EQ(library.symbols[0].reference_prefix, "U");
}

TEST(SymbolLibraryTest, InvalidSymbolsAreRejectedWithReadableErrors)
{
    const std::vector<std::string> invalid = {
        // 根格式错误。
        R"({"format": "other", "format_version": 1, "symbols": []})",
        R"({"format": "simpleeda-symbol-library", "format_version": 2,
            "symbols": [{"name": "A", "sections": [{"name": "A"}]}]})",
        R"({"format": "simpleeda-symbol-library", "format_version": 1, "symbols": []})",
        // 名称空。
        R"({"format": "simpleeda-symbol-library", "format_version": 1,
            "symbols": [{"name": "  ", "sections": [{"name": "A"}]}]})",
        // 没有 section。
        R"({"format": "simpleeda-symbol-library", "format_version": 1,
            "symbols": [{"name": "A", "sections": []}]})",
        // 电源符号没有 power 引脚。
        R"({"format": "simpleeda-symbol-library", "format_version": 1,
            "symbols": [{"class": "power", "name": "VCC",
                         "sections": [{"pins": [{"position": {"x": 0, "y": 0}, "number": "1",
                                   "name": "VCC", "electrical_type": "passive",
                                   "orientation": "up", "length": 0}]}]}]})",
        // 电源符号有两个 power 引脚。
        R"({"format": "simpleeda-symbol-library", "format_version": 1,
            "symbols": [{"class": "power", "name": "VCC",
                         "sections": [{"pins": [
                            {"position": {"x": 0, "y": 0}, "number": "1", "name": "VCC",
                             "electrical_type": "power", "orientation": "up", "length": 0},
                            {"position": {"x": 1, "y": 0}, "number": "2", "name": "VCC",
                             "electrical_type": "power", "orientation": "up", "length": 0}]}]}]})",
        // 端口符号有两个引脚。
        R"({"format": "simpleeda-symbol-library", "format_version": 1,
            "symbols": [{"class": "port", "name": "P",
                         "sections": [{"pins": [
                            {"position": {"x": 0, "y": 0}, "number": "1", "name": "",
                             "electrical_type": "passive", "orientation": "left", "length": 0},
                            {"position": {"x": 1, "y": 0}, "number": "2", "name": "",
                             "electrical_type": "passive", "orientation": "left",
                             "length": 0}]}]}]})",
        // 图框符号没有图幅矩形。
        R"({"format": "simpleeda-symbol-library", "format_version": 1,
            "symbols": [{"class": "sheet_frame", "name": "S",
                         "sections": [{"body": [{"type": "line", "start": {"x": 0, "y": 0},
                                    "end": {"x": 1, "y": 0}}]}]}]})",
        // 图框符号两个矩形。
        R"({"format": "simpleeda-symbol-library", "format_version": 1,
            "symbols": [{"class": "sheet_frame", "name": "S",
                         "sections": [{"body": [
                            {"type": "rectangle", "position": {"x": 0, "y": 0},
                             "size": {"x": 4, "y": 2}},
                            {"type": "rectangle", "position": {"x": 1, "y": 1},
                             "size": {"x": 2, "y": 1}}]}]}]})",
        // 非 part 符号多 section。
        R"({"format": "simpleeda-symbol-library", "format_version": 1,
            "symbols": [{"class": "power", "name": "VCC",
                         "sections": [{"pins": [{"position": {"x": 0, "y": 0}, "number": "1",
                                    "name": "VCC", "electrical_type": "power",
                                    "orientation": "up", "length": 0}]}, {}]}]})",
        // 未知图元。
        R"({"format": "simpleeda-symbol-library", "format_version": 1,
            "symbols": [{"name": "A", "sections": [{"body": [{"type": "hexagon"}]}]}]})",
    };

    for (const std::string& text : invalid) {
        EXPECT_THROW((void)from_symbol_library_json(text), SymbolLibraryJsonError) << text;
    }
}

TEST(SymbolLibraryTest, ValidateReportsClassConstraints)
{
    SymbolDefinition power = make_power();
    EXPECT_EQ(validate_symbol(power), "");

    power.sections[0].pins[0].electrical_type = PinElectricalType::Passive;
    EXPECT_NE(validate_symbol(power).find("power pin"), std::string::npos);

    SymbolDefinition frame = make_sheet_frame();
    frame.sections[0].body.clear();
    EXPECT_NE(validate_symbol(frame).find("frame rectangle"), std::string::npos);

    SymbolDefinition part = make_part();
    part.sections.clear();
    EXPECT_NE(validate_symbol(part).find("at least one section"), std::string::npos);

    // 保存前也要校验，非法库不能落盘。
    SymbolLibrary library;
    library.symbols = {power};
    EXPECT_THROW((void)to_symbol_library_json(library), SymbolLibraryJsonError);
}

TEST(SymbolLibraryTest, SectionRoundTripsThroughDocument)
{
    SymbolSection section;
    section.name = "A";
    section.body = {
        StyledShape{Rectangle{Point2(-2.0, -1.0), Vector2(4.0, 2.0)},
                    Style{0xFF102030u, 0x40FFFFFFu, 1.25}},
        StyledShape{Arc{Point2(0.0, 0.0), 3.0, 0.0, 90.0}, Style{0xFFA0B0C0u, 0u, 0.5}},
        StyledShape{Spline{{{0.0, 0.0}, {1.0, 1.0}, {2.0, 0.0}}}, Style{}},
    };
    section.pins = {
        make_pin(-5.08, 0.0, "1", PinElectricalType::Passive),
        make_pin(5.08, 0.0, "2", PinElectricalType::Output, PinOrientation::Left, 1.5),
    };

    const Document document = section_to_document(section);
    EXPECT_EQ(document.size(), 5u);

    const SymbolSection reparsed = section_from_document(document);
    EXPECT_EQ(reparsed.body.size(), section.body.size());
    EXPECT_EQ(reparsed.pins.size(), section.pins.size());
    EXPECT_EQ(reparsed.body[1].style.stroke_color, 0xFFA0B0C0u);
    EXPECT_DOUBLE_EQ(reparsed.body[0].style.line_width, 1.25);
    EXPECT_EQ(reparsed.pins[1].number, "2");
    EXPECT_EQ(reparsed.pins[1].orientation, PinOrientation::Left);
    EXPECT_DOUBLE_EQ(reparsed.pins[1].length, 1.5);
    // 名称属于库元数据，Document 不承载，因此只比较几何与引脚。
    EXPECT_EQ(reparsed.body, section.body);
    EXPECT_EQ(reparsed.pins, section.pins);
}

TEST(SymbolLibraryTest, SectionFromDocumentRejectsNonSymbolEntities)
{
    Document document;
    document.add(Component{});
    EXPECT_THROW((void)section_from_document(document), std::invalid_argument);
}

TEST(SymbolLibraryTest, FileRoundTripAndMissingFile)
{
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "simpleeda_symbol_library_test.sedalib";
    std::filesystem::remove(path);

    SymbolLibrary library;
    library.symbols = {make_part(), make_power(), make_port(), make_sheet_frame()};
    save_symbol_library_json(library, path);
    ASSERT_TRUE(std::filesystem::exists(path));

    const SymbolLibrary loaded = load_symbol_library_json(path);
    ASSERT_EQ(loaded.symbols.size(), library.symbols.size());
    EXPECT_EQ(loaded.symbols[3].frame_entries.size(), 2u);

    std::filesystem::remove(path);
    EXPECT_THROW((void)load_symbol_library_json(path), SymbolLibraryJsonError);
}

} // namespace