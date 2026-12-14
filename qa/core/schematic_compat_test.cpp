// 旧文件兼容回归：缺 style、缺 symbol、缺多单元字段都能正常打开。

#include "core/io/schematic_json.h"

#include <gtest/gtest.h>

#include <string>

using namespace eda::core;

namespace {

constexpr const char* kLegacyComponent = R"({
  "format": "simpleeda-schematic",
  "format_version": 2,
  "next_id": 2,
  "objects": [
    {
      "id": 1,
      "type": "component",
      "visible": true,
      "locked": false,
      "position": {"x": 1.0, "y": 2.0},
      "rotation": 0.0,
      "mirrored": false,
      "reference": "R1",
      "value": "10k",
      "footprint": "0603",
      "manufacturer_part_number": "",
      "body": []
    }
  ]
})";

const Component* only_component(const Document& document)
{
    for (const auto& [id, object] : document.objects()) {
        (void)id;
        if (const auto* component = std::get_if<Component>(&object.entity)) {
            return component;
        }
    }
    return nullptr;
}

} // namespace

TEST(SchematicCompatTest, MissingStyleFallsBackToDefault)
{
    const Document document = from_json(R"({
      "format": "simpleeda-schematic",
      "format_version": 2,
      "next_id": 2,
      "objects": [
        {"id": 1, "type": "point", "visible": true, "locked": false,
         "position": {"x": 0, "y": 0}}
      ]
    })");
    const Object* object = document.find(ObjectId{1});
    ASSERT_NE(object, nullptr);
    EXPECT_EQ(object->style, Style{});
}

TEST(SchematicCompatTest, MissingSymbolKeepsComponentLoadable)
{
    const Document document = from_json(kLegacyComponent);
    const Component* component = only_component(document);
    ASSERT_NE(component, nullptr);
    EXPECT_EQ(component->reference, "R1");
    EXPECT_TRUE(component->symbol.empty());
}

TEST(SchematicCompatTest, MissingUnitFieldsLoadAsSingleUnit)
{
    const Document document = from_json(kLegacyComponent);
    const Component* component = only_component(document);
    ASSERT_NE(component, nullptr);
    EXPECT_EQ(component->section, 0u);
    EXPECT_EQ(component->section_count, 1u);
    EXPECT_EQ(component->section_suffix, SectionSuffixStyle::Letter);
    // 单单元位号保持 R1，不加后缀。
    EXPECT_EQ(reference_label(*component), "R1");
}

TEST(SchematicCompatTest, OutOfRangeSectionIsRejectedOnLoad)
{
    const std::string text = R"({
      "format": "simpleeda-schematic",
      "format_version": 2,
      "next_id": 2,
      "objects": [
        {"id": 1, "type": "component", "visible": true, "locked": false,
         "position": {"x": 0, "y": 0}, "rotation": 0.0, "mirrored": false,
         "reference": "U1", "value": "OPAMP", "footprint": "",
         "manufacturer_part_number": "", "body": [],
         "section": 3, "section_count": 2}
      ]
    })";
    EXPECT_THROW((void)from_json(text), SchematicJsonError);
}