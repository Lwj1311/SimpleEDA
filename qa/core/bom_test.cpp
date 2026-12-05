#include <gtest/gtest.h>

#include "core/bom.h"

using namespace eda::core;

namespace {

Component make_component(const std::string& reference, const std::string& value,
                         const std::string& footprint, const std::string& mpn = {})
{
    Component component;
    component.reference = reference;
    component.value = value;
    component.footprint = footprint;
    component.manufacturer_part_number = mpn;
    return component;
}

} // namespace

TEST(BomTest, GroupsByValueFootprintAndMpnWithNaturalReferenceOrder)
{
    Document document;
    document.add_component(make_component("R10", "10k", "0603"), {});
    document.add_component(make_component("R2", "10k", "0603"), {});
    document.add_component(make_component("R1", "10k", "0603"), {});
    document.add_component(make_component("R3", "1k", "0603"), {});
    document.add_component(make_component("C1", "100n", "0805"), {});
    // 值与封装相同但料号不同，必须独立分组。
    document.add_component(make_component("U1", "10k", "0603", "MPN-X"), {});
    document.add(Entity{Line{Point2(0, 0), Point2(1, 1)}});

    const auto rows = derive_bom(document);
    ASSERT_EQ(rows.size(), 4);
    // 行按首个位号自然排序：C1 → R1 组 → R3 → U1。
    EXPECT_EQ(rows[0].references, std::vector<std::string>({"C1"}));
    EXPECT_EQ(rows[1].value, "10k");
    EXPECT_EQ(rows[1].footprint, "0603");
    ASSERT_EQ(rows[1].quantity(), 3);
    EXPECT_EQ(rows[1].references, std::vector<std::string>({"R1", "R2", "R10"}));
    EXPECT_EQ(rows[2].references, std::vector<std::string>({"R3"}));
    EXPECT_EQ(rows[3].references, std::vector<std::string>({"U1"}));
    EXPECT_EQ(rows[3].manufacturer_part_number, "MPN-X");
}

TEST(BomTest, CsvEscapesFieldsAndCountsQuantity)
{
    BomRow row;
    row.value = "10k, 1%";
    row.footprint = "0603";
    row.references = {"R1", "R2"};
    const std::string csv = bom_to_csv({row});
    EXPECT_EQ(csv,
              "Item,Quantity,References,Value,Footprint,ManufacturerPartNumber\n"
              "1,2,R1; R2,\"10k, 1%\",0603,\n");
}
