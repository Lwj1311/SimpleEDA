#pragma once

#include <Eigen/Core>
#include <Eigen/Geometry>
#include <vector>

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

// 圆弧采样：角度为度，逆时针从 start 扫到 end（不足一圈时自动补 360°）。
[[nodiscard]] std::vector<Point2> sample_arc(const Point2& center,
                                             double radius,
                                             double start_degrees,
                                             double end_degrees,
                                             int segments = 48);
// Catmull-Rom 样条采样，返回包含首尾的折线点。
[[nodiscard]] std::vector<Point2> sample_spline(const std::vector<Point2>& points,
                                                int samples_per_segment = 16);

} // namespace eda::core
