#ifndef WIRE_SNAP_H
#define WIRE_SNAP_H

#include "core/document.h"
#include "snap_settings.h"
#include <cmath>
#include <optional>
#include <type_traits>
#include <variant>

namespace wire_snap {

inline constexpr double kPi = 3.14159265358979323846;

// 角度转弧度。
inline double degrees_to_radians(double degrees)
{
    return degrees * kPi / 180.0;
}

// 圆弧上的点。
inline eda::core::Point2 arc_point(const eda::core::Arc& arc, double angle_degrees)
{
    const double angle = degrees_to_radians(angle_degrees);
    return eda::core::Point2(arc.center.x() + arc.radius * std::cos(angle),
                             arc.center.y() + arc.radius * std::sin(angle));
}

// 最近的引脚端点（距离不超过给定半径）。
inline std::optional<eda::core::Point2> pin_point(const eda::core::Document& document,
                                                  const eda::core::Point2& cursor,
                                                  double radius)
{
    double best_distance = radius;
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

// 最近的已有对象锚点：导线端点、图元顶点/角点/圆心、器件原点、连接点等。
// exclude 用于排除正在拖拽的对象，避免吸附到自身。
inline std::optional<eda::core::Point2> anchor_point(
    const eda::core::Document& document, const eda::core::Point2& cursor, double radius,
    std::optional<eda::core::ObjectId> exclude = std::nullopt)
{
    double best_distance = radius;
    std::optional<eda::core::Point2> best;
    const auto consider = [&cursor, &best_distance, &best](const eda::core::Point2& candidate) {
        const double distance = (candidate - cursor).norm();
        if (distance <= best_distance) {
            best_distance = distance;
            best = candidate;
        }
    };

    for (const auto& [id, object] : document.objects()) {
        if ((exclude && id == *exclude) || !object.visible) {
            continue;
        }
        std::visit(
            [&consider](const auto& value) {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, eda::core::Line> ||
                              std::is_same_v<T, eda::core::Wire> ||
                              std::is_same_v<T, eda::core::Bus> ||
                              std::is_same_v<T, eda::core::BusEntry>) {
                    consider(value.start);
                    consider(value.end);
                } else if constexpr (std::is_same_v<T, eda::core::Rectangle>) {
                    consider(value.position);
                    consider(value.position + eda::core::Vector2(value.size.x(), 0.0));
                    consider(value.position + eda::core::Vector2(0.0, value.size.y()));
                    consider(value.position + value.size);
                } else if constexpr (std::is_same_v<T, eda::core::Circle>) {
                    consider(value.center);
                } else if constexpr (std::is_same_v<T, eda::core::Arc>) {
                    consider(value.center);
                    consider(arc_point(value, value.start_angle));
                    consider(arc_point(value, value.end_angle));
                } else if constexpr (std::is_same_v<T, eda::core::Polyline> ||
                                     std::is_same_v<T, eda::core::Spline>) {
                    for (const auto& point : value.points) {
                        consider(point);
                    }
                } else if constexpr (std::is_same_v<T, eda::core::Pin>) {
                    consider(value.position);
                } else if constexpr (std::is_same_v<T, eda::core::Point> ||
                                     std::is_same_v<T, eda::core::Junction> ||
                                     std::is_same_v<T, eda::core::NetLabel> ||
                                     std::is_same_v<T, eda::core::Port> ||
                                     std::is_same_v<T, eda::core::Text> ||
                                     std::is_same_v<T, eda::core::Component>) {
                    consider(value.position);
                }
            },
            object.entity);
    }
    return best;
}

inline eda::core::Point2 grid_point(const eda::core::Point2& cursor, double grid_size)
{
    if (grid_size <= 0.0) {
        return cursor;
    }
    const auto snap_value = [grid_size](double value) {
        return std::round(value / grid_size) * grid_size;
    };
    return eda::core::Point2(snap_value(cursor.x()), snap_value(cursor.y()));
}

// 将光标约束到相对 anchor 的 8 个方向（水平、垂直、45°）之一。
// snap_to_grid 为真时按 grid_size 步进，保证端点仍落在网格上。
inline eda::core::Point2 constrain(const eda::core::Point2& anchor,
                                   const eda::core::Point2& cursor,
                                   bool snap_to_grid,
                                   double grid_size)
{
    const double dx = cursor.x() - anchor.x();
    const double dy = cursor.y() - anchor.y();
    int octant = static_cast<int>(std::llround(std::atan2(dy, dx) / (kPi / 4.0)));
    octant = (octant % 8 + 8) % 8;

    const auto snap_length = [snap_to_grid, grid_size](double value) {
        if (!snap_to_grid || grid_size <= 0.0) {
            return value;
        }
        return std::round(value / grid_size) * grid_size;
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

// 统一吸附：引脚端点 > 对象锚点 > 方向约束 > 网格 > 自由坐标。
// free_coordinate 对应按住 Alt；吸附关闭时直接使用自由坐标（约束仍可生效）。
// exclude 用于排除正在拖拽的对象，避免端点吸附到自身。
inline eda::core::Point2 resolve(const eda::core::Document& document,
                                 const eda::core::Point2& cursor,
                                 const eda::core::Point2& anchor,
                                 const SNAP_SETTINGS& settings, bool free_coordinate,
                                 bool constrain_direction, bool allow_pin = true,
                                 std::optional<eda::core::ObjectId> exclude = std::nullopt)
{
    const double radius = settings.pin_radius_ratio * settings.grid_size_mm;
    if (!free_coordinate && settings.snap_enabled) {
        if (settings.snap_to_pins && allow_pin) {
            if (const auto pin = pin_point(document, cursor, radius)) {
                return *pin;
            }
        }
        if (settings.snap_to_anchors) {
            if (const auto anchor_candidate = anchor_point(document, cursor, radius, exclude)) {
                return *anchor_candidate;
            }
        }
    }
    if (constrain_direction) {
        return constrain(anchor, cursor, !free_coordinate && settings.snap_enabled,
                         settings.grid_size_mm);
    }
    if (free_coordinate || !settings.snap_enabled) {
        return cursor;
    }
    return grid_point(cursor, settings.grid_size_mm);
}

// 绘制类工具的常用入口：以光标自身为锚点，不做方向约束。
inline eda::core::Point2 resolve_cursor(const eda::core::Document& document,
                                        const eda::core::Point2& cursor,
                                        const SNAP_SETTINGS& settings, bool free_coordinate,
                                        bool allow_pin = true,
                                        std::optional<eda::core::ObjectId> exclude = std::nullopt)
{
    return resolve(document, cursor, cursor, settings, free_coordinate, false, allow_pin, exclude);
}

} // namespace wire_snap

#endif
