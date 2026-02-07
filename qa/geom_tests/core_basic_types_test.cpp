/*
 * core_basic_types_test.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Unit tests for core basic types including REAL, POINT2D, VECTOR2D
 *              and Eigen-based geometry operations in SimpleEDA.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include <gtest/gtest.h>
// 引入你的核心基础类型头文件
#include <core/core_basic_types.h>

// 测试组1：验证类型别名的基本定义和兼容性
TEST(CoreBasicTypesTest, TypeAliasDefinition) {
    // 验证REAL类型
    REAL num = 3.1415926;
    EXPECT_EQ(typeid(num), typeid(double)); // 确认REAL是double类型

    // 验证2D基础类型
    POINT2D p(10.0, 20.0);
    VECTOR2D v(5.0, 8.0);
    SIZE2D s(100.0, 200.0);
    
    // 验证类型兼容性（Point2D/Vector2D/SIZE2D底层都是Eigen::Vector2d）
    EXPECT_EQ(typeid(p), typeid(Eigen::Vector2d));
    EXPECT_EQ(typeid(v), typeid(Eigen::Vector2d));
    EXPECT_EQ(typeid(s), typeid(Eigen::Vector2d));

    // 验证3D类型
    POINT3D p3(1.0, 2.0, 3.0);
    EXPECT_EQ(typeid(p3), typeid(Eigen::Vector3d));

    // 验证变换类型
    TRANSFORM2D t2d;
    ROTATION2D rot2d(0.0);
    TRANSLATION2D trans2d(1.0, 1.0);
    EXPECT_EQ(typeid(t2d), typeid(Eigen::Affine2d));
    EXPECT_EQ(typeid(rot2d), typeid(Eigen::Rotation2Dd));
    EXPECT_EQ(typeid(trans2d), typeid(Eigen::Translation2d));

    // 验证矩阵类型
    MATRIX2D m2d;
    MATRIX3D m3d;
    EXPECT_EQ(typeid(m2d), typeid(Eigen::Matrix2d));
    EXPECT_EQ(typeid(m3d), typeid(Eigen::Matrix3d));
}

// 测试组2：验证2D类型的基础运算
TEST(CoreBasicTypesTest, Basic2DOperations) {
    // 1. 点/向量的加减乘除
    POINT2D p1(10.0, 20.0);
    POINT2D p2(5.0, 8.0);
    VECTOR2D v(3.0, 4.0);
    
    POINT2D p_add = p1 + v;
    EXPECT_NEAR(p_add.x(), 13.0, 1e-6);
    EXPECT_NEAR(p_add.y(), 24.0, 1e-6);

    POINT2D p_sub = p1 - p2;
    EXPECT_NEAR(p_sub.x(), 5.0, 1e-6);
    EXPECT_NEAR(p_sub.y(), 12.0, 1e-6);

    // 2. 向量数乘
    VECTOR2D v_mul = v * 2.0;
    EXPECT_NEAR(v_mul.x(), 6.0, 1e-6);
    EXPECT_NEAR(v_mul.y(), 8.0, 1e-6);

    // 3. 向量点乘
    REAL dot_product = v.dot(VECTOR2D(4.0, 3.0));
    EXPECT_NEAR(dot_product, 24.0, 1e-6);

    // 4. 尺寸计算
    SIZE2D size(100.0, 200.0);
    EXPECT_NEAR(size.x(), 100.0, 1e-6); // 宽度
    EXPECT_NEAR(size.y(), 200.0, 1e-6); // 高度
}

// 测试组3：验证几何变换的正确性
TEST(CoreBasicTypesTest, GeometricTransformations) {
    // 1. 平移变换
    POINT2D p(10.0, 20.0);
    TRANSLATION2D trans(5.0, 10.0); // 向右平移5，向上平移10
    POINT2D p_trans = trans * p;
    EXPECT_NEAR(p_trans.x(), 15.0, 1e-6);
    EXPECT_NEAR(p_trans.y(), 30.0, 1e-6);

    // 2. 旋转变换（90度，π/2弧度）
    ROTATION2D rot(M_PI / 2);
    POINT2D p_rot = rot * POINT2D(1.0, 0.0); // (1,0)旋转90度后应为(0,1)
    EXPECT_NEAR(p_rot.x(), 0.0, 1e-6);
    EXPECT_NEAR(p_rot.y(), 1.0, 1e-6);

    // 3. 组合变换（平移+旋转）
    TRANSFORM2D t = trans * rot; // 先旋转，后平移
    POINT2D p_combined = t * POINT2D(1.0, 0.0);
    EXPECT_NEAR(p_combined.x(), 5.0, 1e-6);  // 0 + 5
    EXPECT_NEAR(p_combined.y(), 11.0, 1e-6); // 1 + 10
}

// 测试组4：验证3D类型的基础运算（预留扩展）
TEST(CoreBasicTypesTest, Basic3DOperations) {
    POINT3D p3(1.0, 2.0, 3.0);
    VECTOR3D v3(4.0, 5.0, 6.0);
    
    POINT3D p3_add = p3 + v3;
    EXPECT_NEAR(p3_add.x(), 5.0, 1e-6);
    EXPECT_NEAR(p3_add.y(), 7.0, 1e-6);
    EXPECT_NEAR(p3_add.z(), 9.0, 1e-6);

    REAL dot3d = p3.dot(v3);
    EXPECT_NEAR(dot3d, 1*4 + 2*5 + 3*6, 1e-6); // 4+10+18=32
}

// // 主函数：运行所有测试
// int main(int argc, char **argv) {
//     testing::InitGoogleTest(&argc, argv);
//     return RUN_ALL_TESTS();
// }