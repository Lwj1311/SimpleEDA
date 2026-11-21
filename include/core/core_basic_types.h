/*
 * core_basic_types.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Core type definitions and Eigen-based geometry types for SimpleEDA.
 *              Provides type aliases for coordinates, vectors, and matrices.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef CORE_BASIC_TYPES_H
#define CORE_BASIC_TYPES_H

// 仅引入Eigen核心必要头文件
// #include <eigen3/Eigen/Core>
// #include <eigen3/Eigen/Geometry>
#include <Eigen/Core>
#include <Eigen/Geometry>

// ========== 圆周率常量定义 ==========
#ifndef PI
#define PI 3.14159265358979323846264338327950288
#endif

#ifndef M_PI
#define M_PI PI
#endif



// 基础精度类型（统一管控）
using REAL = double;

// 2D核心几何类型（全大写别名）
using POINT2D = Eigen::Vector2<REAL>;    // 2D坐标点
using VECTOR2D = Eigen::Vector2<REAL>;   // 2D向量
using SIZE2D = Eigen::Vector2<REAL>;     // 2D尺寸
using RECT_BOX = Eigen::AlignedBox<REAL, 2>;  // 2D轴对齐包围盒 (AABB)

// 2D几何变换相关（全大写别名）
using TRANSFORM2D = Eigen::Transform<REAL, 2, Eigen::Affine>;
using ROTATION2D = Eigen::Rotation2D<REAL>;         // 2D旋转
using TRANSLATION2D = Eigen::Translation<REAL, 2>;  // 2D平移

// 3D预留类型（全大写别名）
using POINT3D = Eigen::Vector3<REAL>;
using VECTOR3D = Eigen::Vector3<REAL>;
using TRANSFORM3D = Eigen::Transform<REAL, 3, Eigen::Affine>;
using BOX3D = Eigen::AlignedBox<REAL, 3>;    // 3D轴对齐包围盒

// 颜色类型（全大写别名）
using COLOR4D = Eigen::Vector4<REAL>;  // RGBA颜色

// 矩阵类型（全大写别名）
using MATRIX2D = Eigen::Matrix<REAL, 2, 2>;  // 2x2矩阵
using MATRIX3D = Eigen::Matrix<REAL, 3, 3>;  // 3x3矩阵



#endif // CORE_BASIC_TYPES_H