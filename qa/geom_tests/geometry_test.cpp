/*
 * geometry_test.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-01
 * Email: lweijian210@gmail.com
 *
 * Description: Unit tests for geometry classes in SimpleEDA project,
 *              testing line length, rectangle properties, circle area,
 *              polygon container functionality, and Eigen vector math.
 *
 * Last Modified: 2026-02-01
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include <gtest/gtest.h>
#include "../../geometry/geometry.h"

using namespace EdaGeom;

// 测试线段长度计算
TEST(GeometryTest, LineLength) {
    GEOMPOINT2D p1{0.0, 0.0};
    GEOMPOINT2D p2{3.0, 4.0};
    GEOMLINE2D line{p1, p2};

    // 经典 3-4-5 三角形
    EXPECT_DOUBLE_EQ(line.length(), 5.0);
}

// 测试矩形面积与 Eigen 属性
TEST(GeometryTest, RectProperties) {
    GEOMRECT2D rect{{10.0, 10.0}, 100, 50};
    
    EXPECT_EQ(rect.area(), 5000);
    EXPECT_DOUBLE_EQ(rect.origin.x(), 10.0);
    EXPECT_DOUBLE_EQ(rect.origin.y(), 10.0);
}

// 测试圆面积（验证 PI 常量）
TEST(GeometryTest, CircleArea) {
    double r = 2.0;
    GEOMCIRCLE2D circle{{0.0, 0.0}, r};
    
    double expected = 3.14159265358979323846 * r * r;
    EXPECT_NEAR(circle.area(), expected, 1e-9);
}

// 测试多边形 C++17 容器特性
TEST(GeometryTest, PolygonContainer) {
    GEOMPLOY2D poly;
    poly.points.push_back({0, 0});
    poly.points.push_back({10, 0});
    poly.points.push_back({10, 10});

    EXPECT_EQ(poly.points.size(), 3);
    EXPECT_TRUE(poly.isClosed);

    // C++17 结构化绑定遍历 Eigen 点 (需要支持)
    for (const auto& pt : poly.points) {
        EXPECT_GE(pt.x(), 0);
    }
}

// 测试 Eigen 的向量化运算是否在结构体中正常工作
TEST(GeometryTest, EigenVectorMath) {
    GEOMPOINT2D a{1.0, 2.0};
    GEOMPOINT2D b{3.0, 4.0};
    
    // 测试点加法（偏移）
    GEOMPOINT2D c = a + b;
    EXPECT_DOUBLE_EQ(c.x(), 4.0);
    EXPECT_DOUBLE_EQ(c.y(), 6.0);
}