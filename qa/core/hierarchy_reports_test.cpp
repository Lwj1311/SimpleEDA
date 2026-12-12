#include "core/annotation.h"
#include "core/hierarchical_bom.h"
#include "core/hierarchical_erc.h"

#include <gtest/gtest.h>

#include <map>
#include <string>
#include <vector>

namespace {

class TEST_PROVIDER : public eda::core::SHEET_PROVIDER {
public:
    void add_sheet(std::uint64_t id, const std::string& name)
    {
        eda::core::ProjectNode node;
        node.id = id;
        node.name = name;
        node.path = "sheets/" + name + ".json";
        node.type = eda::core::ProjectNodeType::Schematic;
        m_nodes.emplace(id, node);
        m_order.push_back(id);
        m_documents.emplace(id, eda::core::Document{});
    }

    eda::core::Document& document(std::uint64_t id) { return m_documents.at(id); }

    const eda::core::Document* sheet_document(std::uint64_t sheet_id) override
    {
        const auto found = m_documents.find(sheet_id);
        return found == m_documents.end() ? nullptr : &found->second;
    }

    const eda::core::ProjectNode* sheet_node(std::uint64_t sheet_id) const override
    {
        const auto found = m_nodes.find(sheet_id);
        return found == m_nodes.end() ? nullptr : &found->second;
    }

    std::vector<std::uint64_t> sheet_ids() const override { return m_order; }

private:
    std::map<std::uint64_t, eda::core::ProjectNode> m_nodes;
    std::map<std::uint64_t, eda::core::Document> m_documents;
    std::vector<std::uint64_t> m_order;
};

void add_symbol(eda::core::Document& parent, std::uint64_t sheet_id, const std::string& name)
{
    eda::core::SheetSymbol symbol;
    symbol.size = eda::core::Vector2(40.0, 25.0);
    symbol.name = name;
    symbol.sheet_id = sheet_id;
    parent.add_sheet_symbol(symbol, {});
}

eda::core::ObjectId add_resistor(eda::core::Document& document, const std::string& reference,
                                 const std::string& value, const eda::core::Point2& position)
{
    eda::core::Component component;
    component.position = position;
    component.reference = reference;
    component.value = value;
    component.footprint = "0603";
    eda::core::Pin pin;
    pin.number = "1";
    pin.position = position;
    return document.add_component(component, {pin}).added.front();
}

std::size_t count_rule(const std::vector<eda::core::HIER_ERC_VIOLATION>& violations,
                       const std::string& rule)
{
    std::size_t count = 0;
    for (const auto& violation : violations) {
        if (violation.rule == rule) {
            ++count;
        }
    }
    return count;
}

} // namespace

TEST(HierarchyReportsTest, BomCountsMultipleInstancesWithInstancePrefix)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "top");
    provider.add_sheet(2, "power");

    add_resistor(provider.document(2), "R1", "10k", eda::core::Point2(0.0, 0.0));
    add_symbol(provider.document(1), 2, "PWR_A");
    add_symbol(provider.document(1), 2, "PWR_B");

    const auto rows = eda::core::derive_hierarchical_bom(provider, {1});
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows.front().value, "10k");
    EXPECT_EQ(rows.front().quantity(), 2u);
    ASSERT_EQ(rows.front().references.size(), 2u);
    EXPECT_EQ(rows.front().references.at(0), "PWR_A/R1");
    EXPECT_EQ(rows.front().references.at(1), "PWR_B/R1");
}

TEST(HierarchyReportsTest, BomGroupsByValueAndFootprint)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "top");

    add_resistor(provider.document(1), "R1", "10k", eda::core::Point2(0.0, 0.0));
    add_resistor(provider.document(1), "R2", "10k", eda::core::Point2(10.0, 0.0));
    add_resistor(provider.document(1), "R3", "1k", eda::core::Point2(20.0, 0.0));

    const auto rows = eda::core::derive_hierarchical_bom(provider, {1});
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows.at(0).quantity(), 2u);
    EXPECT_EQ(rows.at(1).quantity(), 1u);
}

TEST(HierarchyReportsTest, ErcDetectsMultipleOutputDrivers)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "top");

    eda::core::Component component;
    component.reference = "U1";
    eda::core::Pin first;
    first.number = "1";
    first.electrical_type = eda::core::PinElectricalType::Output;
    eda::core::Pin second;
    second.number = "2";
    second.electrical_type = eda::core::PinElectricalType::Output;
    provider.document(1).add_component(component, {first, second});

    const auto violations = eda::core::run_hierarchical_erc(provider, {1});
    EXPECT_GE(count_rule(violations, "multiple_drivers"), 1u);
}

TEST(HierarchyReportsTest, ErcDetectsUnconnectedPinAndDanglingEntry)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "top");
    provider.add_sheet(2, "power");

    add_resistor(provider.document(2), "R9", "10k", eda::core::Point2(5.0, 5.0));

    eda::core::SheetSymbol symbol;
    symbol.size = eda::core::Vector2(40.0, 25.0);
    symbol.name = "PWR";
    symbol.sheet_id = 2;
    eda::core::SheetEntry entry;
    entry.name = "NC";
    entry.position = eda::core::Point2(100.0, 100.0);
    provider.document(1).add_sheet_symbol(symbol, {entry});

    const auto violations = eda::core::run_hierarchical_erc(provider, {1});
    EXPECT_GE(count_rule(violations, "unconnected_pin"), 1u);
    EXPECT_GE(count_rule(violations, "dangling_entry"), 1u);
}

TEST(HierarchyReportsTest, AnnotationNumbersByPositionAndSkipsLocked)
{
    eda::core::Document document;
    // 位置乱序：先放右上，再放左上，再放左下（锁定项不参与编号）。
    const auto right_top = add_resistor(document, "R7", "10k", eda::core::Point2(50.0, 50.0));
    const auto left_top = add_resistor(document, "R9", "10k", eda::core::Point2(0.0, 50.0));
    const auto left_bottom = add_resistor(document, "R5", "10k", eda::core::Point2(0.0, 0.0));

    // 锁定左下角器件：应保持 R5，不参与重新编号。
    eda::core::Object locked = *document.find(left_bottom);
    locked.locked = true;
    document.update(locked);

    const auto updated = eda::core::plan_reference_annotation(document);
    ASSERT_EQ(updated.size(), 2u);

    std::map<eda::core::ObjectId, std::string> by_id;
    for (const auto& object : updated) {
        by_id.emplace(object.id, std::get<eda::core::Component>(object.entity).reference);
    }
    // y 递减：左上位 R1，右上位 R2。
    EXPECT_EQ(by_id.at(left_top), "R1");
    EXPECT_EQ(by_id.at(right_top), "R2");
    EXPECT_EQ(by_id.count(left_bottom), 0u);
    EXPECT_EQ(std::get<eda::core::Component>(document.find(left_bottom)->entity).reference, "R5");
}
