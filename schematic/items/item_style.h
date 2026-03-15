/*
 * item_style.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-08
 * Email: lweijian210@gmail.com
 *
 * Description: Style definitions for graphics items in SimpleEDA,
 *              including line styles, line caps, and other visual properties.
 *
 * Last Modified: 2026-02-08
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef ITEM_STYLE_H
#define ITEM_STYLE_H

#include <core/core_basic_types.h>

// ========== 图形渲染层命名空间 ==========
namespace eda::graphics {

/**
 * @brief 线型枚举
 */
enum class LINE_STYLE {
    Solid,      // 实线
    Dashed,     // 虚线
    Dotted      // 点线
};

/**
 * @brief 线端点样式枚举
 */
enum class LINE_CAP {
    Round,      // 圆头 (EDA 常用的 Trace 样式)
    Flat,       // 平头
    Square      // 方头
};

/**
 * @brief 点样式枚举
 */
enum class POINT_SHAPE : int {
    Circle = 0,     // 圆形点
    Square,     // 方形点
    Cross       // 十字点
};

/**
 * @brief 线样式结构体
 */
struct LINE_STYLE_DATA {
    COLOR4D color = {0.0, 0.0, 0.0, 1.0}; // 颜色 (RGBA)
    REAL width = 2.0;                     // 线宽 (单位通常是像素或逻辑单位)
    LINE_STYLE style = LINE_STYLE::Solid;   // 线型
    LINE_CAP cap = LINE_CAP::Round;         // 端点样式
};

/**
 * @brief 点样式结构体
 */
struct POINT_SHAPE_DATA {
    COLOR4D color = {0.30, 0.40, 0.70, 1.0}; // 颜色 (RGBA)
    REAL size = 3.0;                      // 点大小 (单位通常是像素或逻辑单位)
    POINT_SHAPE shape = POINT_SHAPE::Circle; // 点样式
};



/**
 * @brief 填充模式枚举
 */
enum class FILL_STYLE {
    None,       // 无填充（透明）
    Solid,      // 实心填充
    Pattern     // 图案填充（如网格、斜纹，可选扩展）
};

/**
 * @brief 矩形样式结构体
 */
struct RECT_STYLE_DATA {
    // 边框属性
    COLOR4D strokeColor = {0.0, 0.0, 0.0, 1.0}; // 边框颜色
    REAL strokeWidth = 1.0;                     // 边框宽度
    LINE_STYLE lineStyle = LINE_STYLE::Solid;   // 边框线型（实线/虚线）

    // 填充属性
    FILL_STYLE fillStyle = FILL_STYLE::None;    // 填充模式
    COLOR4D fillColor = {0.8, 0.8, 0.8, 0.5};   // 填充颜色（带透明度）
    // 矩形特有属性
    REAL cornerRadius = 0.0;                    // 圆角半径（0 为直角）
};



} // namespace eda::graphics

#endif // ITEM_STYLE_H
