#include "stroke_mesh.h"

#include <algorithm>
#include <cmath>

namespace eda::view {

namespace {

using eda::core::Point2;
using eda::core::Vector2;

constexpr double kPi = 3.14159265358979323846;

Vector2 unit(const Vector2& vector)
{
    const double length = vector.norm();
    if (length <= 0.0) {
        return Vector2(0.0, 0.0);
    }
    return Vector2(vector / length);
}

// 顶点三点共线（或退化）时三角形不可见，直接丢弃，避免光栅化空转。
void push_triangle(std::vector<Point2>& out, const Point2& a, const Point2& b, const Point2& c,
                   double area_epsilon)
{
    const double area = (b.x() - a.x()) * (c.y() - a.y()) - (b.y() - a.y()) * (c.x() - a.x());
    if (std::abs(area) <= area_epsilon) {
        return;
    }
    out.push_back(a);
    out.push_back(b);
    out.push_back(c);
}

// 四边形按顶点顺序拆成两个三角形。
void push_quad(std::vector<Point2>& out, const Point2& a, const Point2& b, const Point2& c,
               const Point2& d, double area_epsilon)
{
    push_triangle(out, a, b, c, area_epsilon);
    push_triangle(out, a, c, d, area_epsilon);
}

// 圆头：以顶点为心、半线宽为半径的多边形扇，用于端帽与 180° 折返。
void push_round_join(std::vector<Point2>& out, const Point2& center, double radius,
                     int segments, double area_epsilon)
{
    if (segments < 3) {
        return;
    }
    for (int index = 0; index < segments; ++index) {
        const double start = 2.0 * kPi * index / segments;
        const double end = 2.0 * kPi * (index + 1) / segments;
        push_triangle(out, center,
                      center + Vector2(radius * std::cos(start), radius * std::sin(start)),
                      center + Vector2(radius * std::cos(end), radius * std::sin(end)),
                      area_epsilon);
    }
}

// 拐点补角：只在转角外侧补，内侧两段矩形条本来就互相覆盖。
void push_join(std::vector<Point2>& out, const Point2& point, const Vector2& previous_direction,
               const Vector2& next_direction, double half_width, double miter_limit,
               int round_segments, double area_epsilon)
{
    const double cross = previous_direction.x() * next_direction.y() -
                         previous_direction.y() * next_direction.x();
    const double dot = previous_direction.dot(next_direction);
    if (dot < -0.9999) {
        // 折返：斜接无意义，用圆头把缺口补满。
        push_round_join(out, point, half_width, round_segments, area_epsilon);
        return;
    }
    if (std::abs(cross) < 1.0e-9) {
        return; // 共线，无缺口。
    }
    // 左转（cross > 0）时左侧是内侧，外侧取右侧法线，反之亦然。
    const double side = cross > 0.0 ? -1.0 : 1.0;
    const Vector2 previous_normal = side * Vector2(-previous_direction.y(), previous_direction.x());
    const Vector2 next_normal = side * Vector2(-next_direction.y(), next_direction.x());
    const Vector2 bisector = unit(previous_normal + next_normal);
    const Point2 previous_outer = point + previous_normal * half_width;
    const Point2 next_outer = point + next_normal * half_width;
    if (bisector.isZero(1.0e-12)) {
        push_round_join(out, point, half_width, round_segments, area_epsilon);
        return;
    }
    const double cosine = bisector.dot(previous_normal);
    if (cosine >= 1.0 / miter_limit && cosine > 1.0e-6) {
        const Point2 miter = point + bisector * (half_width / cosine);
        // 斜接区是四边形（外侧两点 + 斜接点 + 拐点）：只画三角形会漏掉贴近拐角的那块。
        push_quad(out, previous_outer, miter, next_outer, point, area_epsilon);
    } else {
        // 斜切：直接连线，转角被削平但没有孔洞。
        push_triangle(out, previous_outer, next_outer, point, area_epsilon);
    }
}

} // namespace

void build_stroke_mesh(const std::vector<Point2>& points, bool closed, double half_width,
                       double miter_limit, int round_segments, std::vector<Point2>& out)
{
    out.clear();
    if (half_width <= 0.0 || points.size() < 2) {
        return;
    }
    // 复用缓冲：渲染时每条图元都会调用一次，避免每帧反复分配。
    static thread_local std::vector<Point2> vertices;
    static thread_local std::vector<Vector2> directions;
    vertices.clear();
    directions.clear();

    const double tolerance = std::max(half_width * 1.0e-3, 1.0e-9);
    const double area_epsilon = half_width * half_width * 1.0e-9;

    // 去掉相邻重复点：重复点会让方向退化、产生无意义的三角形。
    vertices.reserve(points.size());
    for (const Point2& point : points) {
        if (vertices.empty() || (point - vertices.back()).norm() > tolerance) {
            vertices.push_back(point);
        }
    }
    if (closed && vertices.size() >= 2 &&
        (vertices.front() - vertices.back()).norm() <= tolerance) {
        vertices.pop_back();
    }
    if (vertices.size() < 2) {
        return;
    }

    const std::size_t count = vertices.size();
    const std::size_t segment_count = closed ? count : count - 1;
    directions.resize(segment_count);

    for (std::size_t index = 0; index < segment_count; ++index) {
        const Point2& start = vertices[index];
        const Point2& end = vertices[(index + 1) % count];
        directions[index] = unit(end - start);
        if (directions[index].isZero(1.0e-12)) {
            continue;
        }
        const Vector2 normal(-directions[index].y(), directions[index].x());
        const Point2 offset = normal * half_width;
        push_quad(out, start + offset, end + offset, end - offset, start - offset, area_epsilon);
    }

    const std::size_t join_begin = closed ? 0 : 1;
    const std::size_t join_end = closed ? count : (count >= 2 ? count - 1 : 0);
    for (std::size_t index = join_begin; index < join_end; ++index) {
        const std::size_t previous = (index + segment_count - 1) % segment_count;
        push_join(out, vertices[index], directions[previous], directions[index], half_width,
                  miter_limit, round_segments, area_epsilon);
    }
    // 圆头端帽：导线是独立对象，两段在拐角处只有端点相接，方头端帽会露出缺口。
    if (!closed) {
        push_round_join(out, vertices.front(), half_width, round_segments, area_epsilon);
        push_round_join(out, vertices.back(), half_width, round_segments, area_epsilon);
    }
}

std::vector<Point2> build_stroke_mesh(const std::vector<Point2>& points, bool closed,
                                      double half_width, double miter_limit, int round_segments)
{
    std::vector<Point2> mesh;
    build_stroke_mesh(points, closed, half_width, miter_limit, round_segments, mesh);
    return mesh;
}

} // namespace eda::view