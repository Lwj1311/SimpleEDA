#pragma once

#include "core/document.h"

#include <string>
#include <vector>

namespace eda::core {

// 1 mil = 0.0254 mm；设计规则配置以 mil 存储，检查前统一换算到 mm。
inline constexpr double kMilToMillimeter = 0.0254;

enum class DrcSeverity {
    Warning,
    Error,
};

struct DrcConfig {
    double min_trace_width_mm = 10.0 * kMilToMillimeter;
    double min_clearance_mm = 10.0 * kMilToMillimeter;
};

struct DrcViolation {
    DrcSeverity severity = DrcSeverity::Error;
    // 规则标识：trace_width / clearance
    std::string rule;
    std::string message;
    std::vector<ObjectId> objects;
};

// 设计规则检查：导线线宽与导线间距。
// 结果按 Error 优先、再按规则与描述排序，保证输出确定性。
[[nodiscard]] std::vector<DrcViolation> run_drc(const Document& document,
                                                const DrcConfig& config = {});

} // namespace eda::core
