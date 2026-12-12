#include "core/hierarchical_netlist.h"

#include "core/connectivity.h"
#include "core/document.h"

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

// 在指定图纸放置一个器件：一个引脚位于 position。
void add_resistor(eda::core::Document& document, const std::string& reference,
                  const eda::core::Point2& position)
{
    eda::core::Component component;
    component.position = position;
    component.reference = reference;
    eda::core::Pin pin;
    pin.number = "1";
    pin.name = "A";
    pin.position = position;
    document.add_component(component, {pin});
}

eda::core::ObjectId add_symbol(eda::core::Document& parent, std::uint64_t sheet_id,
                               const std::string& name, const std::vector<std::string>& entries,
                               const eda::core::Point2& origin)
{
    eda::core::SheetSymbol symbol;
    symbol.position = origin;
    symbol.size = eda::core::Vector2(40.0, 25.0);
    symbol.name = name;
    symbol.sheet_id = sheet_id;

    std::vector<eda::core::SheetEntry> entry_values;
    for (std::size_t index = 0; index < entries.size(); ++index) {
        eda::core::SheetEntry entry;
        entry.name = entries[index];
        entry.position = eda::core::Point2(origin.x(), origin.y() - 4.0 * static_cast<double>(index));
        entry.orientation = eda::core::PinOrientation::Left;
        entry_values.push_back(entry);
    }
    return parent.add_sheet_symbol(symbol, entry_values).added.front();
}

} // namespace

TEST(HierarchicalNetlistTest, MergesParentEntryWithChildPort)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "top");
    provider.add_sheet(2, "power");

    // 子图纸：端口 VIN → 导线 → R1.1。
    provider.document(2).add(eda::core::Entity{eda::core::Port{
        eda::core::Point2(0.0, 0.0), "VIN", 0.0, eda::core::PortDirection::Input}});
    provider.document(2).add(
        eda::core::Entity{eda::core::Wire{eda::core::Point2(0.0, 0.0),
                                          eda::core::Point2(10.0, 0.0)}});
    add_resistor(provider.document(2), "R1", eda::core::Point2(10.0, 0.0));

    // 父图纸：符号 PWR，入口 VIN 接导线并标 VCC。
    const eda::core::ObjectId symbol_id =
        add_symbol(provider.document(1), 2, "PWR", {"VIN"}, eda::core::Point2(100.0, 100.0));
    provider.document(1).add(
        eda::core::Entity{eda::core::Wire{eda::core::Point2(100.0, 100.0),
                                          eda::core::Point2(90.0, 100.0)}});
    provider.document(1).add(eda::core::Entity{
        eda::core::NetLabel{eda::core::Point2(90.0, 100.0), "VCC"}});
    ASSERT_TRUE(symbol_id);

    const auto netlist = eda::core::derive_hierarchical_netlist(provider, {1});
    ASSERT_TRUE(netlist.errors.empty());
    ASSERT_EQ(netlist.nets.size(), 1u);

    const auto& net = netlist.nets.front();
    // 顶层标签优先于子图纸端口名。
    EXPECT_EQ(net.name, "VCC");
    ASSERT_EQ(net.pins.size(), 1u);
    EXPECT_EQ(net.pins.front().reference, "R1");
    EXPECT_EQ(net.pins.front().instance, "PWR/");
    ASSERT_EQ(net.ports.size(), 1u);
    EXPECT_EQ(net.ports.front(), "PWR/VIN");
    ASSERT_FALSE(net.aliases.empty());
    EXPECT_EQ(net.aliases.front(), "VIN");
}

TEST(HierarchicalNetlistTest, MultipleInstancesAreIsolated)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "top");
    provider.add_sheet(2, "power");

    provider.document(2).add(eda::core::Entity{eda::core::Port{
        eda::core::Point2(0.0, 0.0), "VIN", 0.0, eda::core::PortDirection::Input}});
    provider.document(2).add(
        eda::core::Entity{eda::core::Wire{eda::core::Point2(0.0, 0.0),
                                          eda::core::Point2(10.0, 0.0)}});
    add_resistor(provider.document(2), "R1", eda::core::Point2(10.0, 0.0));

    // 同一子图纸实例化两次，分别接 A_IN、B_IN。
    add_symbol(provider.document(1), 2, "PWR_A", {"VIN"}, eda::core::Point2(0.0, 0.0));
    provider.document(1).add(
        eda::core::Entity{eda::core::Wire{eda::core::Point2(0.0, 0.0),
                                          eda::core::Point2(-10.0, 0.0)}});
    provider.document(1).add(
        eda::core::Entity{eda::core::NetLabel{eda::core::Point2(-10.0, 0.0), "A_IN"}});

    add_symbol(provider.document(1), 2, "PWR_B", {"VIN"}, eda::core::Point2(0.0, 100.0));
    provider.document(1).add(
        eda::core::Entity{eda::core::Wire{eda::core::Point2(0.0, 100.0),
                                          eda::core::Point2(-10.0, 100.0)}});
    provider.document(1).add(
        eda::core::Entity{eda::core::NetLabel{eda::core::Point2(-10.0, 100.0), "B_IN"}});

    const auto netlist = eda::core::derive_hierarchical_netlist(provider, {1});
    ASSERT_EQ(netlist.instances, 3u); // 顶层 + 两个子实例
    ASSERT_EQ(netlist.nets.size(), 2u);

    std::map<std::string, std::string> instance_by_net;
    for (const auto& net : netlist.nets) {
        ASSERT_EQ(net.pins.size(), 1u);
        instance_by_net.emplace(net.name, net.pins.front().instance);
    }
    EXPECT_EQ(instance_by_net.at("A_IN"), "PWR_A/");
    EXPECT_EQ(instance_by_net.at("B_IN"), "PWR_B/");
}

TEST(HierarchicalNetlistTest, CycleReportsErrorAndStopsExpansion)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "a");
    add_symbol(provider.document(1), 1, "SELF", {}, eda::core::Point2(0.0, 0.0));

    const auto netlist = eda::core::derive_hierarchical_netlist(provider, {1});
    ASSERT_FALSE(netlist.errors.empty());
    EXPECT_NE(netlist.errors.front().find("循环引用"), std::string::npos);
}

TEST(HierarchicalNetlistTest, MissingChildSheetReportsError)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "top");
    add_symbol(provider.document(1), 99, "GHOST", {}, eda::core::Point2(0.0, 0.0));

    const auto netlist = eda::core::derive_hierarchical_netlist(provider, {1});
    ASSERT_FALSE(netlist.errors.empty());
}

TEST(HierarchicalNetlistTest, ChildInternalNetKeepsLocalNameAtDeeperDepth)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "top");
    provider.add_sheet(2, "power");

    // 子图纸内部网络：R1.1 —导线— R2.1，标 LOCAL。
    add_resistor(provider.document(2), "R1", eda::core::Point2(0.0, 0.0));
    add_resistor(provider.document(2), "R2", eda::core::Point2(10.0, 0.0));
    provider.document(2).add(
        eda::core::Entity{eda::core::Wire{eda::core::Point2(0.0, 0.0),
                                          eda::core::Point2(10.0, 0.0)}});
    // 标签落在导线中段：需要连接点把它并入该网络。
    provider.document(2).add(
        eda::core::Entity{eda::core::Junction{eda::core::Point2(5.0, 0.0)}});
    provider.document(2).add(
        eda::core::Entity{eda::core::NetLabel{eda::core::Point2(5.0, 0.0), "LOCAL"}});

    add_symbol(provider.document(1), 2, "PWR", {}, eda::core::Point2(0.0, 0.0));

    const auto netlist = eda::core::derive_hierarchical_netlist(provider, {1});
    ASSERT_EQ(netlist.nets.size(), 1u);
    EXPECT_EQ(netlist.nets.front().name, "LOCAL");
    EXPECT_EQ(netlist.nets.front().pins.size(), 2u);
    EXPECT_EQ(netlist.nets.front().pins.front().instance, "PWR/");
}
