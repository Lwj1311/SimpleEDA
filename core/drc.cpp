#include "core/drc.h"

#include "core/geometry.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace eda::core {
namespace {

// 判定“接触/交叉”的几何容差（mm），仅用于跳过已经相连的导线对。
constexpr double kTouchEpsilonMm = 1e-6;
// 规则比较容差，避免浮点误差把刚好达标的线宽/间距误报为违规。
constexpr double kRuleEpsilonMm = 1e-9;

double cross(const Point2& origin, const Point2& first, const Point2& second) noexcept {
    return (first.x() - origin.x()) * (second.y() - origin.y()) -
           (first.y() - origin.y()) * (second.x() - origin.x());
}

bool on_segment(const Point2& point, const Point2& start, const Point2& end) noexcept {
    return std::min(start.x(), end.x()) - kTouchEpsilonMm <= point.x() &&
           point.x() <= std::max(start.x(), end.x()) + kTouchEpsilonMm &&
           std::min(start.y(), end.y()) - kTouchEpsilonMm <= point.y() &&
           point.y() <= std::max(start.y(), end.y()) + kTouchEpsilonMm;
}

bool segments_intersect(const Point2& first_start, const Point2& first_end,
                        const Point2& second_start, const Point2& second_end) noexcept {
    const double d1 = cross(second_start, second_end, first_start);
    const double d2 = cross(second_start, second_end, first_end);
    const double d3 = cross(first_start, first_end, second_start);
    const double d4 = cross(first_start, first_end, second_end);
    const bool straddles_first = (d1 > 0.0 && d2 < 0.0) || (d1 < 0.0 && d2 > 0.0);
    const bool straddles_second = (d3 > 0.0 && d4 < 0.0) || (d3 < 0.0 && d4 > 0.0);
    if (straddles_first && straddles_second) {
        return true;
    }
    // 共线或端点落在另一条线段上同样视为接触。
    if (std::abs(d1) <= kTouchEpsilonMm && on_segment(first_start, second_start, second_end)) {
        return true;
    }
    if (std::abs(d2) <= kTouchEpsilonMm && on_segment(first_end, second_start, second_end)) {
        return true;
    }
    if (std::abs(d3) <= kTouchEpsilonMm && on_segment(second_start, first_start, first_end)) {
        return true;
    }
    if (std::abs(d4) <= kTouchEpsilonMm && on_segment(second_end, first_start, first_end)) {
        return true;
    }
    return false;
}

double segment_distance_squared(const Point2& first_start, const Point2& first_end,
                                const Point2& second_start, const Point2& second_end) noexcept {
    if (segments_intersect(first_start, first_end, second_start, second_end)) {
        return 0.0;
    }
    // 两条不相交线段的最小距离必在某个端点到另一条线段的投影上取得。
    return std::min({distance_squared(first_start, second_start, second_end),
                     distance_squared(first_end, second_start, second_end),
                     distance_squared(second_start, first_start, first_end),
                     distance_squared(second_end, first_start, first_end)});
}

struct WireInfo {
    ObjectId id;
    Point2 start;
    Point2 end;
    double width = 0.0;
};

} // namespace

std::vector<DrcViolation> run_drc(const Document& document, const DrcConfig& config) {
    std::vector<DrcViolation> violations;
    const double min_width = std::max(0.0, config.min_trace_width_mm);
    const double min_clearance = std::max(0.0, config.min_clearance_mm);

    std::vector<WireInfo> wires;
    wires.reserve(document.size());
    for (const auto& [id, object] : document.objects()) {
        const Wire* wire = std::get_if<Wire>(&object.entity);
        if (wire == nullptr) {
            continue;
        }
        const double width = std::max(0.0, object.style.line_width);
        wires.push_back(WireInfo{id, wire->start, wire->end, width});
        if (width + kRuleEpsilonMm < min_width) {
            char buffer[160];
            std::snprintf(buffer, sizeof(buffer),
                          "Wire width %.3f mm is below the minimum %.3f mm", width, min_width);
            violations.push_back(DrcViolation{DrcSeverity::Error, "trace_width", buffer, {id}});
        }
    }

    for (std::size_t first = 0; first < wires.size(); ++first) {
        for (std::size_t second = first + 1; second < wires.size(); ++second) {
            const WireInfo& lhs = wires[first];
            const WireInfo& rhs = wires[second];
            const double distance_squared_value =
                segment_distance_squared(lhs.start, lhs.end, rhs.start, rhs.end);
            // 接触或交叉的导线视为已连接，不做间距检查。
            if (distance_squared_value <= kTouchEpsilonMm * kTouchEpsilonMm) {
                continue;
            }
            const double clearance =
                std::sqrt(distance_squared_value) - (lhs.width + rhs.width) * 0.5;
            if (clearance + kRuleEpsilonMm >= min_clearance) {
                continue;
            }
            char buffer[160];
            std::snprintf(buffer, sizeof(buffer),
                          "Clearance %.3f mm between wires is below the minimum %.3f mm",
                          clearance, min_clearance);
            violations.push_back(
                DrcViolation{DrcSeverity::Error, "clearance", buffer, {lhs.id, rhs.id}});
        }
    }

    std::stable_sort(violations.begin(), violations.end(),
                     [](const DrcViolation& lhs, const DrcViolation& rhs) {
                         if (lhs.severity != rhs.severity) {
                             return lhs.severity == DrcSeverity::Error;
                         }
                         if (lhs.rule != rhs.rule) {
                             return lhs.rule < rhs.rule;
                         }
                         return lhs.message < rhs.message;
                     });
    return violations;
}

} // namespace eda::core
