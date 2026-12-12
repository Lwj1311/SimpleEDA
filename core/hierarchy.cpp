#include "core/hierarchy.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace eda::core {

namespace {

// 端口/入口的名称索引：同名多次出现只保留第一个。
std::map<std::string, PortDirection> ports_by_name(const Document& child)
{
    std::map<std::string, PortDirection> ports;
    for (const auto& [id, object] : child.objects()) {
        (void)id;
        if (const auto* port = std::get_if<Port>(&object.entity)) {
            ports.emplace(port->name, port->direction);
        }
    }
    return ports;
}

std::vector<Object> sheet_entries_of(const Document& parent, ObjectId symbol_id)
{
    std::vector<Object> entries;
    for (const ObjectId child_id : parent.children_of(symbol_id)) {
        if (const Object* object = parent.find(child_id)) {
            if (std::get_if<SheetEntry>(&object->entity) != nullptr) {
                entries.push_back(*object);
            }
        }
    }
    return entries;
}

bool directions_conflict(PortDirection left, PortDirection right)
{
    if (left == PortDirection::Passive || right == PortDirection::Passive) {
        return false;
    }
    return left != right;
}

std::string join_ids(const std::vector<std::uint64_t>& ids)
{
    std::ostringstream stream;
    for (std::size_t index = 0; index < ids.size(); ++index) {
        if (index != 0) {
            stream << " -> ";
        }
        stream << ids[index];
    }
    return stream.str();
}

} // namespace

std::vector<SHEET_ENTRY_DEFINITION> sheet_entry_definitions(const Document& child)
{
    std::vector<SHEET_ENTRY_DEFINITION> definitions;
    for (const auto& [id, object] : child.objects()) {
        (void)id;
        if (const auto* port = std::get_if<Port>(&object.entity)) {
            definitions.push_back(SHEET_ENTRY_DEFINITION{port->name, port->direction});
        }
    }
    return definitions;
}

Point2 sheet_entry_position(const SheetSymbol& symbol, std::size_t index)
{
    return Point2(symbol.position.x(), symbol.position.y() + (symbol.size.y() - kSheetEntryTopMargin) -
                                        kSheetEntrySpacing * static_cast<double>(index));
}

ENTRY_SYNC_PLAN plan_entry_sync(const SheetSymbol& symbol, ObjectId symbol_id,
                                const Document& parent, const Document& child)
{
    ENTRY_SYNC_PLAN plan;
    const std::vector<SHEET_ENTRY_DEFINITION> definitions = sheet_entry_definitions(child);
    const std::vector<Object> existing = sheet_entries_of(parent, symbol_id);

    // 以端口名为键：已有同名入口则保留（沿用当前位置），否则按端口顺序新增。
    std::set<std::string> port_names;
    for (const auto& definition : definitions) {
        port_names.insert(definition.name);
    }

    for (const Object& object : existing) {
        const auto* entry = std::get_if<SheetEntry>(&object.entity);
        if (entry == nullptr) {
            continue;
        }
        if (port_names.count(entry->name) == 0) {
            plan.remove.push_back(object.id);
        }
    }

    std::set<std::string> existing_names;
    for (const Object& object : existing) {
        if (const auto* entry = std::get_if<SheetEntry>(&object.entity)) {
            existing_names.insert(entry->name);
        }
    }

    for (std::size_t index = 0; index < definitions.size(); ++index) {
        const SHEET_ENTRY_DEFINITION& definition = definitions[index];
        if (existing_names.count(definition.name) != 0) {
            continue;
        }
        SheetEntry entry;
        entry.name = definition.name;
        entry.direction = definition.direction;
        entry.position = sheet_entry_position(symbol, index);
        entry.orientation = PinOrientation::Right;
        plan.add.push_back(std::move(entry));
    }
    return plan;
}

SHEET_INSTANCE_TREE collect_sheet_instances(SHEET_PROVIDER& provider,
                                            const std::vector<std::uint64_t>& root_sheet_ids)
{
    SHEET_INSTANCE_TREE tree;

    std::function<void(std::uint64_t, const std::string&, std::size_t,
                       std::vector<std::uint64_t>&)>
        walk = [&](std::uint64_t sheet_id, const std::string& instance, std::size_t depth,
                   std::vector<std::uint64_t>& ancestors) {
            const Document* document = provider.sheet_document(sheet_id);
            tree.instances.push_back(SHEET_INSTANCE{sheet_id, instance, depth, document});
            if (document == nullptr) {
                tree.errors.push_back("图纸（id " + std::to_string(sheet_id) +
                                      "）缺失或无法读取，已跳过");
                return;
            }
            for (const auto& [object_id, object] : document->objects()) {
                (void)object_id;
                const auto* symbol = std::get_if<SheetSymbol>(&object.entity);
                if (symbol == nullptr) {
                    continue;
                }
                const std::string child_instance =
                    instance + (symbol->name.empty() ? "Sheet" + std::to_string(symbol->sheet_id)
                                                     : symbol->name) +
                    "/";
                if (std::find(ancestors.begin(), ancestors.end(), symbol->sheet_id) !=
                    ancestors.end()) {
                    tree.errors.push_back("检测到图纸循环引用：" + child_instance +
                                          "，已停止展开");
                    continue;
                }
                ancestors.push_back(symbol->sheet_id);
                walk(symbol->sheet_id, child_instance, depth + 1, ancestors);
                ancestors.pop_back();
            }
        };

    for (const std::uint64_t root : root_sheet_ids) {
        std::vector<std::uint64_t> ancestors{root};
        walk(root, std::string{}, 0, ancestors);
    }
    return tree;
}

std::vector<HIERARCHY_ISSUE> validate_hierarchy(SHEET_PROVIDER& provider)
{
    std::vector<HIERARCHY_ISSUE> issues;
    const std::vector<std::uint64_t> sheet_ids = provider.sheet_ids();

    // 邻接表：图纸 -> 其图纸符号引用的子图纸，用于环检测。
    std::map<std::uint64_t, std::vector<std::uint64_t>> edges;

    for (const std::uint64_t sheet_id : sheet_ids) {
        const Document* parent = provider.sheet_document(sheet_id);
        if (parent == nullptr) {
            issues.push_back(HIERARCHY_ISSUE{HIERARCHY_SEVERITY::Error, sheet_id, {},
                                              "图纸文件缺失或无法读取"});
            continue;
        }

        std::map<std::string, std::uint64_t> instance_names;
        for (const auto& [object_id, object] : parent->objects()) {
            const auto* symbol = std::get_if<SheetSymbol>(&object.entity);
            if (symbol == nullptr) {
                continue;
            }
            edges[sheet_id].push_back(symbol->sheet_id);

            // 1) 引用的子图纸是否存在于项目中、是否可读取。
            const ProjectNode* node = provider.sheet_node(symbol->sheet_id);
            if (node == nullptr) {
                issues.push_back(HIERARCHY_ISSUE{
                    HIERARCHY_SEVERITY::Error, sheet_id, object_id,
                    "图纸符号「" + symbol->name + "」引用的图纸不存在（节点已删除或 ID 无效）"});
                continue;
            }
            const Document* child = provider.sheet_document(symbol->sheet_id);
            if (child == nullptr) {
                issues.push_back(HIERARCHY_ISSUE{
                    HIERARCHY_SEVERITY::Error, sheet_id, object_id,
                    "图纸符号「" + symbol->name + "」引用的图纸文件缺失或无法读取"});
                continue;
            }

            // 2) 同一图纸内实例名不可重复。
            if (!symbol->name.empty()) {
                const auto [it, inserted] = instance_names.emplace(symbol->name, object_id.value);
                if (!inserted) {
                    issues.push_back(HIERARCHY_ISSUE{
                        HIERARCHY_SEVERITY::Error, sheet_id, object_id,
                        "同一图纸内存在重复的图纸符号实例名「" + symbol->name + "」"});
                }
            }

            // 3) 入口与子图纸端口一一对应、方向一致。
            const std::map<std::string, PortDirection> ports = ports_by_name(*child);
            std::set<std::string> used_ports;
            std::set<std::string> entry_names;
            for (const Object& entry_object : sheet_entries_of(*parent, object_id)) {
                const auto* entry = std::get_if<SheetEntry>(&entry_object.entity);
                if (entry == nullptr) {
                    continue;
                }
                if (!entry_names.insert(entry->name).second) {
                    issues.push_back(HIERARCHY_ISSUE{
                        HIERARCHY_SEVERITY::Error, sheet_id, entry_object.id,
                        "图纸符号「" + symbol->name + "」存在重复入口「" + entry->name + "」"});
                }
                const auto port = ports.find(entry->name);
                if (port == ports.end()) {
                    issues.push_back(HIERARCHY_ISSUE{
                        HIERARCHY_SEVERITY::Error, sheet_id, entry_object.id,
                        "入口「" + entry->name + "」在子图纸「" + symbol->name +
                            "」中没有同名端口"});
                    continue;
                }
                used_ports.insert(entry->name);
                if (directions_conflict(entry->direction, port->second)) {
                    issues.push_back(HIERARCHY_ISSUE{
                        HIERARCHY_SEVERITY::Warning, sheet_id, entry_object.id,
                        "入口「" + entry->name + "」方向与子图纸端口方向不一致"});
                }
            }

            // 4) 子图纸端口未在父图纸引出。
            for (const auto& [name, direction] : ports) {
                (void)direction;
                if (used_ports.count(name) == 0) {
                    issues.push_back(HIERARCHY_ISSUE{
                        HIERARCHY_SEVERITY::Warning, sheet_id, object_id,
                        "子图纸「" + symbol->name + "」的端口「" + name + "」未引出到父图纸"});
                }
            }
        }
    }

    // 5) 图纸循环引用：三色 DFS，回边即为环。
    std::map<std::uint64_t, int> color; // 0 未访问，1 访问中，2 已完成
    std::function<void(std::uint64_t, std::vector<std::uint64_t>&)> visit =
        [&](std::uint64_t sheet_id, std::vector<std::uint64_t>& stack) {
            color[sheet_id] = 1;
            stack.push_back(sheet_id);
            for (const std::uint64_t child : edges[sheet_id]) {
                const auto found = color.find(child);
                if (found != color.end() && found->second == 1) {
                    // 截取栈中从 child 开始的部分，形成环路径。
                    const auto begin = std::find(stack.begin(), stack.end(), child);
                    std::vector<std::uint64_t> cycle(begin, stack.end());
                    cycle.push_back(child);
                    issues.push_back(HIERARCHY_ISSUE{
                        HIERARCHY_SEVERITY::Error, sheet_id, {},
                        "检测到图纸循环引用：" + join_ids(cycle)});
                } else if (found == color.end()) {
                    visit(child, stack);
                }
            }
            stack.pop_back();
            color[sheet_id] = 2;
        };

    for (const std::uint64_t sheet_id : sheet_ids) {
        if (color.find(sheet_id) == color.end()) {
            std::vector<std::uint64_t> stack;
            visit(sheet_id, stack);
        }
    }

    std::stable_sort(issues.begin(), issues.end(),
                     [](const HIERARCHY_ISSUE& left, const HIERARCHY_ISSUE& right) {
                         return left.sheet_id < right.sheet_id;
                     });
    return issues;
}

} // namespace eda::core
