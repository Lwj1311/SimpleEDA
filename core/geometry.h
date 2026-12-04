#pragma once

#include <Eigen/Core>
#include <Eigen/Geometry>

namespace eda::core {

using Point2 = Eigen::Vector2d;
using Vector2 = Eigen::Vector2d;
using Rect2 = Eigen::AlignedBox2d;
using ViewMatrix = Eigen::Affine2d;

[[nodiscard]] bool is_finite(const Point2& point) noexcept;
[[nodiscard]] bool is_finite(const Rect2& rect) noexcept;

[[nodiscard]] Rect2 make_rect(const Point2& first, const Point2& second) noexcept;
[[nodiscard]] Rect2 expanded(const Rect2& rect, double amount) noexcept;

[[nodiscard]] double distance_squared(const Point2& point,
                                      const Point2& segment_start,
                                      const Point2& segment_end) noexcept;
[[nodiscard]] bool segment_intersects(const Point2& start,
                                      const Point2& end,
                                      const Rect2& rect) noexcept;

} // namespace eda::core
