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
    // 规则标识：duplicate_reference / missing_reference / unconnected_pin /
    // label_conflict / multiple_drivers / bus_entry
    std::string rule;
    std::string message;
    std::vector<ObjectId> objects;
};

// 电气规则检查：位号、未连接引脚、命名冲突、多输出驱动与总线入口连接。
// 结果按 Error 优先、再按规则与描述排序，保证输出确定性。
[[nodiscard]] std::vector<ErcViolation> run_erc(const Document& document);

} // namespace eda::core
