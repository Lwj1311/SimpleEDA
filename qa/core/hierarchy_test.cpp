#include "core/commands.h"
#include "core/hierarchy.h"

#include <gtest/gtest.h>

#include <map>
#include <string>
#include <vector>

namespace {

// 内存版图纸提供者：直接注册图纸文档与项目节点，便于构造层次结构。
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

std::vector<eda::core::SheetEntry> entries_of(const eda::core::Document& document,
                                              eda::core::ObjectId symbol_id)
{
    std::vector<eda::core::SheetEntry> entries;
    for (const auto id : document.children_of(symbol_id)) {
        if (const auto* object = document.find(id)) {
            if (const auto* entry = std::get_if<eda::core::SheetEntry>(&object->entity)) {
                entries.push_back(*entry);
            }
        }
    }
    return entries;
}

std::size_t count_issues(const std::vector<eda::core::HIERARCHY_ISSUE>& issues,
                         eda::core::HIERARCHY_SEVERITY severity)
{
    std::size_t count = 0;
    for (const auto& issue : issues) {
        if (issue.severity == severity) {
            ++count;
        }
    }
    return count;
}

} // namespace

TEST(HierarchyTest, PlanSyncAddsMissingAndRemovesStaleEntries)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "top");
    provider.add_sheet(2, "power");

    // 子图纸有两个端口；父图纸已有 VIN（位置被手动挪过）与一个失效入口 OLD。
    provider.document(2).add(eda::core::Entity{
        eda::core::Port{{0.0, 0.0}, "VIN", 0.0, eda::core::PortDirection::Input}});
    provider.document(2).add(eda::core::Entity{
        eda::core::Port{{0.0, 5.0}, "VOUT", 0.0, eda::core::PortDirection::Output}});

    eda::core::SheetSymbol symbol;
    symbol.position = eda::core::Point2(10.0, 20.0);
    symbol.size = eda::core::Vector2(40.0, 25.0);
    symbol.name = "PWR";
    symbol.sheet_id = 2;

    eda::core::SheetEntry vin;
    vin.position = eda::core::Point2(3.0, 4.0);
    vin.name = "VIN";
    vin.direction = eda::core::PortDirection::Input;
    eda::core::SheetEntry stale;
    stale.name = "OLD";
    stale.direction = eda::core::PortDirection::Passive;

    const auto change = provider.document(1).add_sheet_symbol(symbol, {vin, stale});
    const eda::core::ObjectId symbol_id = change.added.front();

    const eda::core::ENTRY_SYNC_PLAN plan = eda::core::plan_entry_sync(
        symbol, symbol_id, provider.document(1), provider.document(2));

    ASSERT_EQ(plan.add.size(), 1u);
    EXPECT_EQ(plan.add.front().name, "VOUT");
    EXPECT_EQ(plan.add.front().direction, eda::core::PortDirection::Output);
    ASSERT_EQ(plan.remove.size(), 1u);

    // 仍然有效的 VIN 保留原位置，不做重排。
    const auto entries = entries_of(provider.document(1), symbol_id);
    for (const auto& entry : entries) {
        if (entry.name == "VIN") {
            EXPECT_DOUBLE_EQ(entry.position.x(), 3.0);
            EXPECT_DOUBLE_EQ(entry.position.y(), 4.0);
        }
    }
}

TEST(HierarchyTest, CleanHierarchyHasNoIssues)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "top");
    provider.add_sheet(2, "power");

    provider.document(2).add(eda::core::Entity{
        eda::core::Port{{0.0, 0.0}, "VIN", 0.0, eda::core::PortDirection::Input}});

    eda::core::SheetSymbol symbol;
    symbol.size = eda::core::Vector2(40.0, 25.0);
    symbol.name = "PWR";
    symbol.sheet_id = 2;
    eda::core::SheetEntry entry;
    entry.name = "VIN";
    entry.direction = eda::core::PortDirection::Input;
    provider.document(1).add_sheet_symbol(symbol, {entry});

    const auto issues = eda::core::validate_hierarchy(provider);
    EXPECT_TRUE(issues.empty());
}

TEST(HierarchyTest, EntryWithoutPortAndUnexposedPortAreReported)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "top");
    provider.add_sheet(2, "power");

    provider.document(2).add(eda::core::Entity{
        eda::core::Port{{0.0, 0.0}, "VIN", 0.0, eda::core::PortDirection::Input}});
    provider.document(2).add(eda::core::Entity{
        eda::core::Port{{0.0, 5.0}, "GND", 0.0, eda::core::PortDirection::Passive}});

    eda::core::SheetSymbol symbol;
    symbol.size = eda::core::Vector2(40.0, 25.0);
    symbol.name = "PWR";
    symbol.sheet_id = 2;
    eda::core::SheetEntry entry;
    entry.name = "TYPO"; // 子图纸没有这个端口
    entry.direction = eda::core::PortDirection::Input;
    provider.document(1).add_sheet_symbol(symbol, {entry});

    const auto issues = eda::core::validate_hierarchy(provider);
    EXPECT_GE(count_issues(issues, eda::core::HIERARCHY_SEVERITY::Error), 1u);
    // VIN 与 GND 都未引出，各产生一条警告。
    EXPECT_GE(count_issues(issues, eda::core::HIERARCHY_SEVERITY::Warning), 2u);
}

TEST(HierarchyTest, DuplicateInstanceNameIsError)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "top");
    provider.add_sheet(2, "power");

    for (int index = 0; index < 2; ++index) {
        eda::core::SheetSymbol symbol;
        symbol.size = eda::core::Vector2(40.0, 25.0);
        symbol.name = "PWR";
        symbol.sheet_id = 2;
        provider.document(1).add_sheet_symbol(symbol, {});
    }

    const auto issues = eda::core::validate_hierarchy(provider);
    EXPECT_GE(count_issues(issues, eda::core::HIERARCHY_SEVERITY::Error), 1u);
}

TEST(HierarchyTest, MissingSheetReferenceIsError)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "top");

    eda::core::SheetSymbol symbol;
    symbol.size = eda::core::Vector2(40.0, 25.0);
    symbol.name = "GHOST";
    symbol.sheet_id = 999; // 不存在的节点
    provider.document(1).add_sheet_symbol(symbol, {});

    const auto issues = eda::core::validate_hierarchy(provider);
    EXPECT_GE(count_issues(issues, eda::core::HIERARCHY_SEVERITY::Error), 1u);
}

TEST(HierarchyTest, SheetCycleIsDetected)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "a");
    provider.add_sheet(2, "b");

    eda::core::SheetSymbol to_b;
    to_b.size = eda::core::Vector2(40.0, 25.0);
    to_b.name = "B";
    to_b.sheet_id = 2;
    provider.document(1).add_sheet_symbol(to_b, {});

    eda::core::SheetSymbol to_a;
    to_a.size = eda::core::Vector2(40.0, 25.0);
    to_a.name = "A";
    to_a.sheet_id = 1;
    provider.document(2).add_sheet_symbol(to_a, {});

    const auto issues = eda::core::validate_hierarchy(provider);
    bool cycle_reported = false;
    for (const auto& issue : issues) {
        if (issue.message.find("循环引用") != std::string::npos) {
            cycle_reported = true;
        }
    }
    EXPECT_TRUE(cycle_reported);
}

TEST(HierarchyTest, SyncIsSingleUndoStep)
{
    eda::core::Document document;
    eda::core::CommandHistory history;

    eda::core::SheetSymbol symbol;
    symbol.size = eda::core::Vector2(40.0, 25.0);
    symbol.name = "PWR";
    symbol.sheet_id = 2;
    eda::core::SheetEntry stale;
    stale.name = "OLD";
    const auto created = history.add_sheet_symbol(document, symbol, {stale});
    const eda::core::ObjectId symbol_id = created.added.front();

    eda::core::SheetEntry added;
    added.name = "VIN";
    added.direction = eda::core::PortDirection::Input;
    const eda::core::ObjectId stale_id = created.added.back();

    history.sync_sheet_entries(document, symbol_id, {added}, {stale_id});
    ASSERT_EQ(document.children_of(symbol_id).size(), 1u);
    EXPECT_EQ(std::get<eda::core::SheetEntry>(
                  document.find(document.children_of(symbol_id).front())->entity)
                  .name,
              "VIN");

    history.undo(document);
    const auto children = document.children_of(symbol_id);
    ASSERT_EQ(children.size(), 1u);
    EXPECT_EQ(std::get<eda::core::SheetEntry>(document.find(children.front())->entity).name,
              "OLD");

    history.redo(document);
    const auto redone = document.children_of(symbol_id);
    ASSERT_EQ(redone.size(), 1u);
    EXPECT_EQ(std::get<eda::core::SheetEntry>(document.find(redone.front())->entity).name,
              "VIN");
}

TEST(HierarchyTest, SelfReferenceIsCycle)
{
    TEST_PROVIDER provider;
    provider.add_sheet(1, "self");

    eda::core::SheetSymbol symbol;
    symbol.size = eda::core::Vector2(40.0, 25.0);
    symbol.name = "SELF";
    symbol.sheet_id = 1;
    provider.document(1).add_sheet_symbol(symbol, {});

    const auto issues = eda::core::validate_hierarchy(provider);
    bool cycle_reported = false;
    for (const auto& issue : issues) {
        if (issue.message.find("循环引用") != std::string::npos) {
            cycle_reported = true;
        }
    }
    EXPECT_TRUE(cycle_reported);
}
