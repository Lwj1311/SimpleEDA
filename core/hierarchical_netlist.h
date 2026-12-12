#ifndef CORE_HIERARCHICAL_NETLIST_H
#define CORE_HIERARCHICAL_NETLIST_H

#include "core/hierarchy.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace eda::core {

// 打平后的引脚：保留所属图纸实例路径与器件位号，便于多实例区分。
struct HIER_PIN {
    std::string instance; // 实例路径（顶层为空，子图纸形如 "电源A/"）
    std::string reference;
    std::string pin_number;
    std::string pin_name;

    // 展示用标签：实例/位号.引脚号 (引脚名)。
    [[nodiscard]] std::string label() const;
};

// 打平后的网络：由各图纸局部网络经“图纸入口 ↔ 端口”合并而成。
struct HIER_NET {
    std::string name;
    // 同一网络在不同图纸中的其它命名，用于核对。
    std::vector<std::string> aliases;
    std::vector<HIER_PIN> pins;
    // 已带实例前缀的端口名。
    std::vector<std::string> ports;
    std::size_t wires = 0;
    std::size_t junctions = 0;
};

struct HierarchicalNetlist {
    std::vector<HIER_NET> nets;
    // 展开过程中的问题：图纸缺失、循环引用等。
    std::vector<std::string> errors;
    // 实际展开的图纸实例数（同一子图纸多次实例化会计多次）。
    std::size_t instances = 0;
};

// 从指定的顶层图纸递归展开，按“图纸符号入口名 = 子图纸端口名”合并网络。
// 同一子图纸的多个实例互相隔离：内部网络与位号均带实例路径前缀。
[[nodiscard]] HierarchicalNetlist derive_hierarchical_netlist(
    SHEET_PROVIDER& provider, const std::vector<std::uint64_t>& root_sheet_ids);

} // namespace eda::core

#endif // CORE_HIERARCHICAL_NETLIST_H
