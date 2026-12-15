#include "stroke_mesh.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <gtest/gtest.h>

namespace {

using eda::core::Point2;

double edge_sign(const Point2& a, const Point2& b, const Point2& point)
{
    return (b.x() - a.x()) * (point.y() - a.y()) - (b.y() - a.y()) * (point.x() - a.x());
}

bool mesh_covers(const std::vector<Point2>& mesh, const Point2& point)
{
    for (std::size_t index = 0; index + 2 < mesh.size(); index += 3) {
        const double first = edge_sign(mesh[index], mesh[index + 1], point);
        const double second = edge_sign(mesh[index + 1], mesh[index + 2], point);
        const double third = edge_sign(mesh[index + 2], mesh[index], point);
        const bool negative =
            first < -1.0e-12 || second < -1.0e-12 || third < -1.0e-12;
        const bool positive =
            first > 1.0e-12 || second > 1.0e-12 || third > 1.0e-12;
        if (!(negative && positive)) {
            return true; // 点落在该三角形内（含边上）。
        }
    }
    return false;
}

double distance_to_segment(const Point2& point, const Point2& start, const Point2& end)
{
    const Point2 direction = end - start;
    const double length_squared = direction.squaredNorm();
    if (length_squared <= 0.0) {
        return (point - start).norm();
    }
    double t = (point - start).dot(direction) / length_squared;
    t = std::clamp(t, 0.0, 1.0);
    return (point - (start + t * direction)).norm();
}

// 描边等价于「折线」与「半径 h 的圆盘」的闵可夫斯基和，因此折线上任意一点
// 周围 h 半径内都必须被网格覆盖；半径取 0.48h 避开浮点边界。
void expect_disc_covered(const std::vector<Point2>& mesh, const Point2& center, double half_width)
{
    const double radius = half_width * 0.48;
    for (int ix = -10; ix <= 10; ++ix) {
        for (int iy = -10; iy <= 10; ++iy) {
            const Point2 sample = center + Point2(radius * ix / 10.0, radius * iy / 10.0);
            if ((sample - center).norm() > radius) {
                continue;
            }
            ASSERT_TRUE(mesh_covers(mesh, sample))
                << "缺口位于 (" << sample.x() << ", " << sample.y() << ")";
        }
    }
}

TEST(StrokeMesh, StraightSegmentProducesQuadAndRoundCaps)
{
    const std::vector<Point2> points = {Point2(0.0, 0.0), Point2(10.0, 0.0)};
    const std::vector<Point2> mesh = eda::view::build_stroke_mesh(points, false, 0.5);
    EXPECT_GE(mesh.size(), 6u);
    expect_disc_covered(mesh, points.front(), 0.5);
    expect_disc_covered(mesh, points.back(), 0.5);
    expect_disc_covered(mesh, Point2(5.0, 0.0), 0.5);
}

TEST(StrokeMesh, RightAngleJoinCoversVertexDisc)
{
    const std::vector<Point2> points = {Point2(0.0, 0.0), Point2(10.0, 0.0), Point2(10.0, 10.0)};
    const std::vector<Point2> mesh = eda::view::build_stroke_mesh(points, false, 0.5);
    ASSERT_FALSE(mesh.empty());
    expect_disc_covered(mesh, points[1], 0.5);
    // 直角外侧的斜接方角也要填满。
    EXPECT_TRUE(mesh_covers(mesh, Point2(10.4, -0.4)));
    EXPECT_TRUE(mesh_covers(mesh, Point2(10.45, -0.45)));
}

TEST(StrokeMesh, ClosedSquareCoversCornersAndEdges)
{
    const std::vector<Point2> corners = {Point2(0.0, 0.0), Point2(10.0, 0.0), Point2(10.0, 6.0),
                                         Point2(0.0, 6.0)};
    const std::vector<Point2> mesh = eda::view::build_stroke_mesh(corners, true, 0.25);
    ASSERT_FALSE(mesh.empty());
    for (const Point2& corner : corners) {
        expect_disc_covered(mesh, corner, 0.25);
    }
    expect_disc_covered(mesh, Point2(5.0, 0.0), 0.25);
    expect_disc_covered(mesh, Point2(0.0, 3.0), 0.25);
}

TEST(StrokeMesh, DuplicatePointsAreFiltered)
{
    const std::vector<Point2> duplicated = {Point2(0.0, 0.0), Point2(0.0, 0.0), Point2(5.0, 0.0)};
    const std::vector<Point2> cleaned = {Point2(0.0, 0.0), Point2(5.0, 0.0)};
    const std::vector<Point2> duplicated_mesh =
        eda::view::build_stroke_mesh(duplicated, false, 0.5);
    const std::vector<Point2> cleaned_mesh = eda::view::build_stroke_mesh(cleaned, false, 0.5);
    EXPECT_EQ(duplicated_mesh.size(), cleaned_mesh.size());
    expect_disc_covered(duplicated_mesh, Point2(5.0, 0.0), 0.5);
}

TEST(StrokeMesh, FoldBackStillCoversVertex)
{
    // 180° 折返：斜接无意义，退化成圆头，但绝不允许留下缺口。
    const std::vector<Point2> points = {Point2(0.0, 0.0), Point2(5.0, 0.0), Point2(0.0, 0.02)};
    const std::vector<Point2> mesh = eda::view::build_stroke_mesh(points, false, 0.5);
    ASSERT_FALSE(mesh.empty());
    expect_disc_covered(mesh, points[1], 0.5);
    for (const Point2& vertex : mesh) {
        EXPECT_TRUE(std::isfinite(vertex.x()));
        EXPECT_TRUE(std::isfinite(vertex.y()));
    }
}

TEST(StrokeMesh, SharpTurnRespectsMiterLimit)
{
    const double half_width = 0.5;
    const std::vector<Point2> points = {Point2(-5.0, 0.02), Point2(0.0, 0.0), Point2(5.0, 0.02)};
    const std::vector<Point2> mesh = eda::view::build_stroke_mesh(points, false, half_width, 4.0);
    ASSERT_FALSE(mesh.empty());
    expect_disc_covered(mesh, points[1], half_width);
    for (const Point2& vertex : mesh) {
        // 斜接长度被 miter_limit 钳住：任何顶点到折线的距离都不超过 limit 倍半线宽。
        const double distance = std::min(distance_to_segment(vertex, points[0], points[1]),
                                         distance_to_segment(vertex, points[1], points[2]));
        EXPECT_LE(distance, half_width * 4.0 + 1.0e-9);
    }
}

TEST(StrokeMesh, DegenerateInputProducesNothing)
{
    EXPECT_TRUE(eda::view::build_stroke_mesh({}, false, 0.5).empty());
    EXPECT_TRUE(eda::view::build_stroke_mesh({Point2(1.0, 1.0)}, false, 0.5).empty());
    EXPECT_TRUE(eda::view::build_stroke_mesh({Point2(1.0, 1.0), Point2(2.0, 2.0)}, false, 0.0)
                    .empty());
}

} // namespace