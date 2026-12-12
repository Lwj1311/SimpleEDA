#ifndef CORE_HIERARCHICAL_ERC_H
#define CORE_HIERARCHICAL_ERC_H

#include "core/erc.h"
#include "core/hierarchy.h"

#include <cstdint>
#include <string>
#include <vector>

namespace eda::core {

// 跨图纸电气规则检查的结果：保留实例路径，便于定位到具体图纸实例。
struct HIER_ERC_VIOLATION {
    ErcSeverity severity = ErcSeverity::Warning;
    // 规则标识：multiple_drivers / unconnected_pin / dangling_entry
    std::string rule;
    std::string message;
    std::string instance;
    std::uint64_t sheet_id = 0;
};

// 递归展开项目后逐图纸检查：多输出驱动（跨图纸合并后的网络）、
// 单引脚网络、以及未连接任何导线的图纸入口。
[[nodiscard]] std::vector<HIER_ERC_VIOLATION> run_hierarchical_erc(
    SHEET_PROVIDER& provider, const std::vector<std::uint64_t>& root_sheet_ids);

} // namespace eda::core

#endif // CORE_HIERARCHICAL_ERC_H
