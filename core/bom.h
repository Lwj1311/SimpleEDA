#pragma once

#include "core/document.h"

#include <cstddef>
#include <string>
#include <vector>

namespace eda::core {

// BOM 行：同一 值 + 封装 + 制造商料号 的元器件归为一组。
struct BomRow {
    std::string value;
    std::string footprint;
    std::string manufacturer_part_number;
    // 组内全部位号，按自然顺序排序（R2 排在 R10 前）。
    std::vector<std::string> references;

    [[nodiscard]] std::size_t quantity() const noexcept { return references.size(); }
};

// 从文档全部 Component 推导 BOM，行按首个位号的自然顺序排列。
[[nodiscard]] std::vector<BomRow> derive_bom(const Document& document);

// 生成 BOM CSV 文本（不含字节序标记）：
// Item,Quantity,References,Value,Footprint,ManufacturerPartNumber
[[nodiscard]] std::string bom_to_csv(const std::vector<BomRow>& rows);

} // namespace eda::core
