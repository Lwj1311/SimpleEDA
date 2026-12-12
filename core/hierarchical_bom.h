#ifndef CORE_HIERARCHICAL_BOM_H
#define CORE_HIERARCHICAL_BOM_H

#include "core/hierarchy.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace eda::core {

// 层次 BOM 行：同一 值 + 封装 + 制造商料号 的器件归为一组。
struct HIER_BOM_ROW {
    std::string value;
    std::string footprint;
    std::string manufacturer_part_number;
    // 组内全部位号，带实例路径前缀（顶层无前缀），多实例子图纸各自占一行记录。
    std::vector<std::string> references;

    [[nodiscard]] std::size_t quantity() const noexcept { return references.size(); }
};

// 递归汇总项目全部图纸实例的器件；同一子图纸的多个实例按位置分别计数。
[[nodiscard]] std::vector<HIER_BOM_ROW> derive_hierarchical_bom(
    SHEET_PROVIDER& provider, const std::vector<std::uint64_t>& root_sheet_ids);

// 生成层次 BOM CSV 文本（不含字节序标记）：
// Item,Quantity,References,Value,Footprint,ManufacturerPartNumber
[[nodiscard]] std::string hierarchical_bom_to_csv(const std::vector<HIER_BOM_ROW>& rows);

} // namespace eda::core

#endif // CORE_HIERARCHICAL_BOM_H
