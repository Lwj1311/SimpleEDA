#include <gtest/gtest.h>

#include "core/io/schematic_json.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace eda::core;

namespace {

constexpr const char* kValidText = R"({
  "format": "simpleeda-schematic",
  "format_version": 2,
  "next_id": 9,
  "objects": [
    {
      "id": 1,
      "type": "line",
      "style": {"stroke_color": 4278190080, "fill_color": 0, "line_width": 0.2},
      "visible": true,
      "locked": false,
      "start": {"x": 0.0, "y": 0.0},
      "end": {"x": 10.0, "y": 0.0}
    },
    {
      "id": 2,
      "type": "rectangle",
      "style": {"stroke_color": 4278190080, "fill_color": 2181038080, "line_width": 0.1},
      "visible": true,
      "locked": false,
      "position": {"x": 2.0, "y": 3.0},
      "size": {"x": 4.0, "y": 5.0}
    },
    {
      "id": 3,
      "type": "point",
      "style": {"stroke_color": 4294901760, "fill_color": 0, "line_width": 0.5},
      "visible": false,
      "locked": true,
      "position": {"x": -1.5, "y": 2.5}
    }
  ]
})";

std::string repeat_object_with_same_id() {
    return R"({
      "format": "simpleeda-schematic",
      "format_version": 2,
      "next_id": 3,
      "objects": [
        {"id": 1, "type": "point", "style": {"stroke_color": 1, "fill_color": 0, "line_width": 0.1},
         "visible": true, "locked": false, "position": {"x": 0, "y": 0}},
        {"id": 1, "type": "point", "style": {"stroke_color": 1, "fill_color": 0, "line_width": 0.1},
         "visible": true, "locked": false, "position": {"x": 1, "y": 1}}
      ]
    })";
}

} // namespace

TEST(SchematicJsonTest, TextRoundTripKeepsIdsGeometryStyleAndFlags) {
    Document document = from_json(kValidText);
    ASSERT_EQ(document.size(), 3);
    EXPECT_EQ(document.next_id().value, 9);

    const auto* line = document.find(ObjectId{1});
    ASSERT_NE(line, nullptr);
    EXPECT_TRUE(std::holds_alternative<Line>(line->entity));
    EXPECT_DOUBLE_EQ(std::get<Line>(line->entity).end.x(), 10.0);

    const auto* rectangle = document.find(ObjectId{2});
    ASSERT_NE(rectangle, nullptr);
    ASSERT_TRUE(std::holds_alternative<Rectangle>(rectangle->entity));
    EXPECT_DOUBLE_EQ(std::get<Rectangle>(rectangle->entity).size.y(), 5.0);
    EXPECT_EQ(rectangle->style.fill_color, 2181038080u);

    const auto* point = document.find(ObjectId{3});
    ASSERT_NE(point, nullptr);
    EXPECT_FALSE(point->visible);
    EXPECT_TRUE(point->locked);

    const std::string text = to_json(document);
    EXPECT_NE(text.find("simpleeda-schematic"), std::string::npos);
    EXPECT_NE(text.find("\"format_version\": 3"), std::string::npos);
    const Document reparsed = from_json(text);
    EXPECT_TRUE(reparsed.objects() == document.objects());
    EXPECT_EQ(reparsed.next_id().value, document.next_id().value);
}

TEST(SchematicJsonTest, PageSettingsDefaultAndRoundTrip) {
    // 旧文件没有 page 字段：默认按 A4 打开。
    const Document legacy = from_json(kValidText);
    EXPECT_EQ(legacy.page().size, PageSize::A4);

    Document document;
    PageSettings page;
    page.size = PageSize::A1;
    document.set_page(page);

    const Document reparsed = from_json(to_json(document));
    EXPECT_EQ(reparsed.page().size, PageSize::A1);

    // 非法幅面必须被拒绝。
    EXPECT_THROW((void)from_json(R"({"format": "simpleeda-schematic",
        "format_version": 3, "page": {"size": "B2"}, "next_id": 1, "objects": []})"),
                 SchematicJsonError);
}

TEST(SchematicJsonTest, InvalidDocumentsAreRejected) {
    const std::vector<std::string> invalid_documents = {
        "not json",
        R"({"format_version": 2, "next_id": 2, "objects": []})",
        R"({"format": "other", "format_version": 2, "next_id": 2, "objects": []})",
        // 旧版 v1 文件不再兼容。
        R"({"format": "simpleeda-schematic", "format_version": 1, "next_id": 2, "objects": []})",
        R"({"format": "simpleeda-schematic", "format_version": 2, "next_id": 0, "objects": []})",
        R"({"format": "simpleeda-schematic", "format_version": 2, "next_id": 2, "objects": {}})",
        repeat_object_with_same_id(),
        R"({"format": "simpleeda-schematic", "format_version": 2, "next_id": 2, "objects": [
            {"id": 0, "type": "point", "style": {"stroke_color": 1, "fill_color": 0, "line_width": 0.1},
             "visible": true, "locked": false, "position": {"x": 0, "y": 0}}]})",
        R"({"format": "simpleeda-schematic", "format_version": 2, "next_id": 2, "objects": [
            {"id": 1, "type": "circle", "style": {"stroke_color": 1, "fill_color": 0, "line_width": 0.1},
             "visible": true, "locked": false, "position": {"x": 0, "y": 0}}]})",
        R"({"format": "simpleeda-schematic", "format_version": 2, "next_id": 2, "objects": [
            {"id": 1, "type": "point", "style": {"stroke_color": 1, "fill_color": 0, "line_width": 0.1},
             "visible": 1, "locked": false, "position": {"x": 0, "y": 0}}]})",
        R"({"format": "simpleeda-schematic", "format_version": 2, "next_id": 2, "objects": [
            {"id": 1, "type": "point", "style": {"stroke_color": 1, "fill_color": 0, "line_width": -1.0},
             "visible": true, "locked": false, "position": {"x": 0, "y": 0}}]})",
        R"({"format": "simpleeda-schematic", "format_version": 2, "next_id": 2, "objects": [
            {"id": 1, "type": "point", "style": {"stroke_color": 1, "fill_color": 0, "line_width": 0.1},
             "visible": true, "locked": false, "position": {"x": "0", "y": 0}}]})",
        R"({"format": "simpleeda-schematic", "format_version": 2, "next_id": 2, "objects": [
            {"id": 1, "type": "point", "style": {"stroke_color": 1, "fill_color": 0, "line_width": 0.1},
             "visible": true, "locked": false, "position": {"x": 1e400, "y": 0}}]})",
        // 缺少 type 分支必填字段。
        R"({"format": "simpleeda-schematic", "format_version": 2, "next_id": 2, "objects": [
            {"id": 1, "type": "wire", "style": {"stroke_color": 1, "fill_color": 0, "line_width": 0.1},
             "visible": true, "locked": false, "start": {"x": 0, "y": 0}}]})",
        // 游离 Pin：父对象不存在。
        R"({"format": "simpleeda-schematic", "format_version": 2, "next_id": 3, "objects": [
            {"id": 1, "type": "pin", "style": {"stroke_color": 1, "fill_color": 0, "line_width": 0.1},
             "visible": true, "locked": false, "parent_id": 2, "position": {"x": 0, "y": 0},
             "number": "1", "name": "A", "electrical_type": "passive",
             "orientation": "right", "length": 2.5}]})",
        // next_id 未大于最大对象 ID。
        R"({"format": "simpleeda-schematic", "format_version": 2, "next_id": 1, "objects": [
            {"id": 1, "type": "point", "style": {"stroke_color": 1, "fill_color": 0, "line_width": 0.1},
             "visible": true, "locked": false, "position": {"x": 0, "y": 0}}]})",
    };

    for (const auto& text : invalid_documents) {
        EXPECT_THROW((void)from_json(text), SchematicJsonError) << text;
    }
}

TEST(SchematicJsonTest, FailedLoadPreservesExistingDocument) {
    Document document;
    const ChangeSet changes = document.add(Point{Point2(3, 4)});
    ASSERT_FALSE(changes.added.empty());
    const ObjectId original_id = changes.added.front();
    const std::uint64_t original_revision = document.revision();
    const ObjectId original_next_id = document.next_id();

    EXPECT_THROW(load_from_json(document, "not json"), SchematicJsonError);
    // v1 文件同样被拒绝，且不破坏当前文档。
    EXPECT_THROW(load_from_json(document, R"({"format": "simpleeda-schematic",
        "format_version": 1, "next_id": 2, "objects": []})"), SchematicJsonError);
    EXPECT_EQ(document.size(), 1);
    EXPECT_EQ(document.revision(), original_revision);
    EXPECT_EQ(document.next_id(), original_next_id);
    ASSERT_NE(document.find(original_id), nullptr);
}

TEST(SchematicJsonTest, FileRoundTripAndMissingFile) {
    Document document = from_json(kValidText);
    const auto path = std::filesystem::temp_directory_path() / "simpleeda_core_json_test.json";

    save_json(document, path);
    ASSERT_TRUE(std::filesystem::exists(path));
    const Document loaded = load_json(path);
    EXPECT_TRUE(loaded.objects() == document.objects());
    EXPECT_EQ(loaded.next_id(), document.next_id());

    std::error_code error;
    std::filesystem::remove(path, error);

    EXPECT_THROW((void)load_json(path), SchematicJsonError);
    const auto unwritable = std::filesystem::temp_directory_path() / "simpleeda_missing_dir" / "x.json";
    EXPECT_THROW(save_json(document, unwritable), SchematicJsonError);
}
