#pragma once

#include "core/document.h"

#include <string>
#include <vector>

namespace eda::core {

enum class ErcSeverity {
    Warning,
    Error,
};

struct ErcViolation {
    ErcSeverity severity = ErcSeverity::Warning;
    // 规则标识：duplicate_reference / missing_reference / unconnected_pin / label_conflict
    std::string rule;
    std::string message;
    std::vector<ObjectId> objects;
};

// 基础电气规则检查：重复位号、缺失位号、未连接引脚与网络标签冲突。
// 结果按 Error 优先、再按规则与描述排序，保证输出确定性。
[[nodiscard]] std::vector<ErcViolation> run_erc(const Document& document);

} // namespace eda::core
