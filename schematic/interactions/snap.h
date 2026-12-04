#ifndef WIRE_SNAP_H
#define WIRE_SNAP_H

#include "core/document.h"
#include <cmath>
#include <optional>
#include <variant>

namespace wire_snap {

inline constexpr double kGridSize = 1.27;
inline constexpr double kPinSnapRadius = 0.6 * kGridSize;
inline constexpr double kPi = 3.14159265358979323846;

// 最近的引脚端点（距离不超过 0.6 个网格）。
inline std::optional<eda::core::Point2> pin_point(const eda::core::Document& document,
                                                  const eda::core::Point2& cursor)
{
    double best_distance = kPinSnapRadius;
    std::optional<eda::core::Point2> best;
    for (const auto& [id, object] : document.objects()) {
        (void)id;
        const auto* pin = std::get_if<eda::core::Pin>(&object.entity);
        if (pin == nullptr) {
            continue;
        }
        const double distance = (pin->position - cursor).norm();
        if (distance <= best_distance) {
            best_distance = distance;
            best = pin->position;
        }
    }
    return best;
}

inline eda::core::Point2 grid_point(const eda::core::Point2& cursor)
{
    const auto snap_value = [](double value) { return std::round(value / kGridSize) * kGridSize; };
    return eda::core::Point2(snap_value(cursor.x()), snap_value(cursor.y()));
}

// 将光标约束到相对 anchor 的 8 个方向（水平、垂直、45°）之一。
// snap_to_grid 为真时按 1.27mm 步进，保证端点仍落在网格上。
inline eda::core::Point2 constrain(const eda::core::Point2& anchor,
                                   const eda::core::Point2& cursor,
                                   bool snap_to_grid)
{
    const double dx = cursor.x() - anchor.x();
    const double dy = cursor.y() - anchor.y();
    int octant = static_cast<int>(std::llround(std::atan2(dy, dx) / (kPi / 4.0)));
    octant = (octant % 8 + 8) % 8;

    const auto snap_length = [snap_to_grid](double value) {
        return snap_to_grid ? std::round(value / kGridSize) * kGridSize : value;
    };

    if (octant % 2 == 0) {
        // 水平或垂直：保留位移较大的轴。
        if (octant == 0 || octant == 4) {
            return eda::core::Point2(anchor.x() + snap_length(dx), anchor.y());
        }
        return eda::core::Point2(anchor.x(), anchor.y() + snap_length(dy));
    }

    // 45° 方向：两个轴取相同步进，保持精确对角。
    const double magnitude = snap_length((std::abs(dx) + std::abs(dy)) * 0.5);
    const double sign_x = (octant == 1 || octant == 7) ? 1.0 : -1.0;
    const double sign_y = (octant == 1 || octant == 3) ? 1.0 : -1.0;
    return eda::core::Point2(anchor.x() + sign_x * magnitude,
                             anchor.y() + sign_y * magnitude);
}

// 统一吸附：引脚端点 > 方向约束（Shift）> 1.27mm 网格 > 自由坐标（Alt）。
inline eda::core::Point2 resolve(const eda::core::Document& document,
                                 const eda::core::Point2& cursor,
                                 const eda::core::Point2& anchor,
                                 bool free_coordinate,
                                 bool constrain_direction)
{
    if (!free_coordinate) {
        if (const auto pin = pin_point(document, cursor)) {
            return *pin;
        }
    }
    if (constrain_direction) {
        return constrain(anchor, cursor, !free_coordinate);
    }
    return free_coordinate ? cursor : grid_point(cursor);
}

} // namespace wire_snap

#endif // WIRE_SNAP_H
