#include "core/hierarchical_netlist.h"

#include "core/connectivity.h"

#include <algorithm>
#include <functional>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <tuple>
#include <utility>

namespace eda::core {

namespace {

constexpr std::size_t kNoNode = std::numeric_limits<std::size_t>::max();

// 局部网络的打平元数据：所属实例、深度与命名候选。
struct GLOBAL_NET {
    std::string instance;
    std::size_t depth = 0;
    std::vector<std::string> names;
    std::vector<HIER_PIN> pins;
    std::vector<std::string> port_names;
    std::size_t wires = 0;
    std::size_t junctions = 0;
};

// 展开后的图纸实例节点。
struct NODE {
    std::uint64_t sheet_id = 0;
    std::string instance;
    std::size_t depth = 0;
    const Document* document = nullptr;
    std::size_t net_base = 0; // 本节点局部网络在全局列表中的起始下标
    Netlist local;
    std::vector<ObjectId> symbols;
    std::vector<std::size_t> children; // 与 symbols 一一对应，缺失/成环为 kNoNode
};

class DisjointSet {
public:
    explicit DisjointSet(std::size_t size) : m_parent(size), m_rank(size, 0)
    {
        std::iota(m_parent.begin(), m_parent.end(), std::size_t{0});
    }

    std::size_t find(std::size_t node)
    {
        while (m_parent[node] != node) {
            m_parent[node] = m_parent[m_parent[node]];
            node = m_parent[node];
        }
        return node;
    }

    void unite(std::size_t first, std::size_t second)
    {
        std::size_t a = find(first);
        std::size_t b = find(second);
        if (a == b) {
            return;
        }
        if (m_rank[a] < m_rank[b]) {
            std::swap(a, b);
        }
        m_parent[b] = a;
        if (m_rank[a] == m_rank[b]) {
            ++m_rank[a];
        }
    }

private:
    std::vector<std::size_t> m_parent;
    std::vector<int> m_rank;
};

std::string instance_name_of(const SheetSymbol& symbol)
{
    return symbol.name.empty() ? "Sheet" + std::to_string(symbol.sheet_id) : symbol.name;
}

HIER_PIN make_pin(const Document& document, ObjectId pin_id, const std::string& instance)
{
    HIER_PIN result;
    result.instance = instance;
    const Object* object = document.find(pin_id);
    if (object == nullptr) {
        return result;
    }
    const auto* pin = std::get_if<Pin>(&object->entity);
    if (pin == nullptr) {
        return result;
    }
    result.pin_number = pin->number;
    result.pin_name = pin->name;
    if (const Object* parent = document.find(pin->parent_id)) {
        if (const auto* component = std::get_if<Component>(&parent->entity)) {
            result.reference = component->reference;
        }
    }
    return result;
}

GLOBAL_NET make_global_net(const Net& net, const Document& document, const std::string& instance,
                           std::size_t depth)
{
    GLOBAL_NET result;
    result.instance = instance;
    result.depth = depth;
    result.wires = net.wires.size();
    result.junctions = net.junctions.size();
    result.names = net.label_texts;
    result.names.insert(result.names.end(), net.port_texts.begin(), net.port_texts.end());
    result.port_names = net.port_texts;
    for (const ObjectId pin : net.pins) {
        result.pins.push_back(make_pin(document, pin, instance));
    }
    return result;
}

} // namespace

std::string HIER_PIN::label() const
{
    std::string result = instance;
    result += reference.empty() ? "?" : reference;
    if (!pin_number.empty()) {
        result += '.';
        result += pin_number;
    }
    if (!pin_name.empty()) {
        result += " (";
        result += pin_name;
        result += ')';
    }
    return result;
}

HierarchicalNetlist derive_hierarchical_netlist(SHEET_PROVIDER& provider,
                                                const std::vector<std::uint64_t>& root_sheet_ids)
{
    HierarchicalNetlist result;
    std::vector<NODE> nodes;
    std::vector<GLOBAL_NET> globals;

    // 递归展开：同一图纸在祖先链上重复出现即视为循环，停止下钻并记录错误。
    // 注意：nodes 在递归中会扩容，任何位置都只通过下标访问，不持有引用。
    std::function<std::size_t(std::uint64_t, const std::string&, std::size_t,
                              std::vector<std::uint64_t>&)>
        build = [&](std::uint64_t sheet_id, const std::string& instance, std::size_t depth,
                    std::vector<std::uint64_t>& ancestors) -> std::size_t {
        const std::size_t node_index = nodes.size();
        nodes.push_back(NODE{});
        nodes[node_index].sheet_id = sheet_id;
        nodes[node_index].instance = instance;
        nodes[node_index].depth = depth;
        nodes[node_index].net_base = globals.size();
        ++result.instances;

        const Document* document = provider.sheet_document(sheet_id);
        if (document == nullptr) {
            result.errors.push_back("图纸（id " + std::to_string(sheet_id) +
                                    "）缺失或无法读取，已跳过");
            return node_index;
        }
        nodes[node_index].document = document;
        nodes[node_index].local = derive_netlist(*document);
        for (const Net& net : nodes[node_index].local.nets) {
            globals.push_back(make_global_net(net, *document, instance, depth));
        }

        // 先收集符号，再逐个展开；展开后按索引写回，避免引用失效。
        std::vector<std::pair<ObjectId, SheetSymbol>> symbols;
        for (const auto& [object_id, object] : document->objects()) {
            if (const auto* symbol = std::get_if<SheetSymbol>(&object.entity)) {
                symbols.emplace_back(object_id, *symbol);
            }
        }
        for (const auto& [object_id, symbol] : symbols) {
            nodes[node_index].symbols.push_back(object_id);
            const std::string child_instance = instance + instance_name_of(symbol) + "/";
            if (std::find(ancestors.begin(), ancestors.end(), symbol.sheet_id) !=
                ancestors.end()) {
                result.errors.push_back("检测到图纸循环引用：" + child_instance +
                                        "，已停止展开");
                nodes[node_index].children.push_back(kNoNode);
                continue;
            }
            ancestors.push_back(symbol.sheet_id);
            const std::size_t child = build(symbol.sheet_id, child_instance, depth + 1, ancestors);
            ancestors.pop_back();
            nodes[node_index].children.push_back(child);
        }
        return node_index;
    };

    for (const std::uint64_t root : root_sheet_ids) {
        std::vector<std::uint64_t> ancestors{root};
        build(root, std::string{}, 0, ancestors);
    }

    DisjointSet sets(globals.size());

    // 合并：父实例中“某图纸符号的入口所在网络”与“子实例中同名端口所在网络”。
    for (std::size_t node_index = 0; node_index < nodes.size(); ++node_index) {
        const NODE& node = nodes[node_index];
        if (node.document == nullptr) {
            continue;
        }
        for (std::size_t index = 0; index < node.symbols.size(); ++index) {
            const std::size_t child_index = node.children[index];
            if (child_index == kNoNode) {
                continue;
            }
            const NODE& child = nodes[child_index];
            // 入口名 -> 父实例网络下标（只统计属于本符号自己的入口）。
            std::map<std::string, std::size_t> entry_nets;
            for (std::size_t net_index = 0; net_index < node.local.nets.size(); ++net_index) {
                for (const ObjectId entry_id : node.local.nets[net_index].sheet_entries) {
                    const Object* entry_object = node.document->find(entry_id);
                    if (entry_object == nullptr) {
                        continue;
                    }
                    const auto* entry = std::get_if<SheetEntry>(&entry_object->entity);
                    if (entry == nullptr || entry->parent_id != node.symbols[index]) {
                        continue;
                    }
                    entry_nets.emplace(entry->name, node.net_base + net_index);
                }
            }
            for (std::size_t net_index = 0; net_index < child.local.nets.size(); ++net_index) {
                for (const std::string& port_name : child.local.nets[net_index].port_texts) {
                    const auto found = entry_nets.find(port_name);
                    if (found != entry_nets.end()) {
                        sets.unite(child.net_base + net_index, found->second);
                    }
                }
            }
        }
    }

    // 按连通分量汇总为打平网络；命名候选记录来源深度，越浅优先级越高。
    struct GROUP {
        HIER_NET net;
        std::map<std::string, std::size_t> name_depth; // 名称 -> 最早出现的深度
    };
    std::map<std::size_t, std::size_t> root_to_group;
    std::vector<GROUP> groups;
    for (std::size_t index = 0; index < globals.size(); ++index) {
        const std::size_t root = sets.find(index);
        std::size_t group_index = 0;
        const auto found = root_to_group.find(root);
        if (found == root_to_group.end()) {
            group_index = groups.size();
            root_to_group.emplace(root, group_index);
            groups.push_back(GROUP{});
        } else {
            group_index = found->second;
        }

        const GLOBAL_NET& source = globals[index];
        GROUP& target = groups[group_index];
        for (const HIER_PIN& pin : source.pins) {
            target.net.pins.push_back(pin);
        }
        for (const std::string& name : source.port_names) {
            const std::string qualified =
                source.instance.empty() ? name : source.instance + name;
            if (std::find(target.net.ports.begin(), target.net.ports.end(), qualified) ==
                target.net.ports.end()) {
                target.net.ports.push_back(qualified);
            }
        }
        target.net.wires += source.wires;
        target.net.junctions += source.junctions;
        for (const std::string& name : source.names) {
            if (name.empty()) {
                continue;
            }
            const auto existing = target.name_depth.find(name);
            if (existing == target.name_depth.end() || source.depth < existing->second) {
                target.name_depth[name] = source.depth;
            }
        }
    }

    // 依据深度挑选网络名：最浅图层的名称优先，其余记作别名；无名称则自动编号。
    std::size_t auto_index = 0;
    for (GROUP& group : groups) {
        HIER_NET& net = group.net;
        if (group.name_depth.empty()) {
            net.name = "N$" + std::to_string(++auto_index);
        } else {
            std::string best;
            std::size_t best_depth = std::numeric_limits<std::size_t>::max();
            for (const auto& [name, depth] : group.name_depth) {
                if (depth < best_depth || (depth == best_depth && name < best)) {
                    best = name;
                    best_depth = depth;
                }
            }
            net.name = best;
            for (const auto& [name, depth] : group.name_depth) {
                (void)depth;
                if (name != best) {
                    net.aliases.push_back(name);
                }
            }
        }
        std::sort(net.pins.begin(), net.pins.end(),
                  [](const HIER_PIN& left, const HIER_PIN& right) {
                      if (left.instance != right.instance) {
                          return left.instance < right.instance;
                      }
                      if (left.reference != right.reference) {
                          return left.reference < right.reference;
                      }
                      return left.pin_number < right.pin_number;
                  });
        std::sort(net.ports.begin(), net.ports.end());
        std::sort(net.aliases.begin(), net.aliases.end());
        result.nets.push_back(std::move(net));
    }

    std::sort(result.nets.begin(), result.nets.end(),
              [](const HIER_NET& left, const HIER_NET& right) { return left.name < right.name; });
    return result;
}

} // namespace eda::core
