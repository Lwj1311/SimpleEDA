/*
 * units.h
 *
 * 作者: 刘伟健
 * 日期: 2026-02-07
 * 邮箱: lweijian210@gmail.com
 *
 * 描述: SimpleEDA绘图单位和转换因子的定义。
 *
 * 最后修改: 2026-02-07
 * 最后修改者: 刘伟健
 *
 * 版权所有 (c) 2026 SimpleEDA。保留所有权利。
 */

#ifndef UNITS_H
#define UNITS_H

/**
 * @brief SimpleEDA绘图单位定义
 * 
 * 参考KiCad的做法，我们使用：
 * - 内部单位: 1单位 = 1纳米 (1 nm)
 * - 1 mm = 1,000,000 nm
 * - 1 mil = 25,400 nm
 * - 1英寸 = 25.4毫米
 */

namespace Units {

// 转换因子
constexpr double MIL_TO_MM = 0.0254;       // 1 mil = 0.0254毫米
constexpr double MM_TO_MIL = 1.0 / MIL_TO_MM;  // 1毫米 = 39.3701 mils
constexpr double INCH_TO_MM = 25.4;         // 1英寸 = 25.4毫米
constexpr double MM_TO_INCH = 1.0 / INCH_TO_MM;  // 1毫米 = 0.0393701英寸
constexpr double MM_TO_NM = 1e6;            // 1毫米 = 1,000,000纳米
constexpr double NM_TO_MM = 1e-6;            // 1纳米 = 0.000001毫米
constexpr double MIL_TO_NM = MIL_TO_MM * MM_TO_NM;  // 1 mil = 25,400纳米
constexpr double NM_TO_MIL = 1.0 / MIL_TO_NM;  // 1纳米 = 3.937e-5 mil

// 内部单位定义
constexpr double INTERNAL_UNIT_TO_NM = 1.0;       // 1内部单位 = 1 nm
constexpr double NM_TO_INTERNAL_UNIT = 1.0;       // 1 nm = 1内部单位
constexpr double INTERNAL_UNIT_TO_MM = 1e-6;      // 1内部单位 = 1e-6 mm
constexpr double MM_TO_INTERNAL_UNIT = 1e6;       // 1 mm = 1,000,000内部单位
constexpr double INTERNAL_UNIT_TO_MIL = 1e-6 / 0.0254;  // 1内部单位 = 3.937e-5 mil
constexpr double MIL_TO_INTERNAL_UNIT = 25400.0;  // 1 mil = 25,400内部单位

// 常见网格大小（内部单位，单位为nm）
constexpr double GRID_SIZE_100MIL = 100.0 * MIL_TO_INTERNAL_UNIT;     // 100 mil网格
constexpr double GRID_SIZE_50MIL = 50.0 * MIL_TO_INTERNAL_UNIT;       // 50 mil网格
constexpr double GRID_SIZE_25MIL = 25.0 * MIL_TO_INTERNAL_UNIT;       // 25 mil网格
constexpr double GRID_SIZE_10MIL = 10.0 * MIL_TO_INTERNAL_UNIT;       // 10 mil网格
constexpr double GRID_SIZE_0_5MM = 0.5 * MM_TO_INTERNAL_UNIT;         // 0.5 mm网格
constexpr double GRID_SIZE_0_1MM = 0.1 * MM_TO_INTERNAL_UNIT;         // 0.1 mm网格

// 单位转换辅助函数
inline double mil_to_mm(double mil) {
    return mil * MIL_TO_MM;
}

inline double mm_to_mil(double mm) {
    return mm * MM_TO_MIL;
}

inline double internal_to_mm(double internal) {
    return internal * INTERNAL_UNIT_TO_MM;
}

inline double mm_to_internal(double mm) {
    return mm * MM_TO_INTERNAL_UNIT;
}

inline double internal_to_mil(double internal) {
    return internal * INTERNAL_UNIT_TO_MIL;
}

inline double mil_to_internal(double mil) {
    return mil * MIL_TO_INTERNAL_UNIT;
}

inline double internal_to_nm(double internal) {
    return internal * INTERNAL_UNIT_TO_NM;
}

inline double nm_to_internal(double nm) {
    return nm * NM_TO_INTERNAL_UNIT;
}

inline double mm_to_nm(double mm) {
    return mm * MM_TO_NM;
}

inline double nm_to_mm(double nm) {
    return nm * NM_TO_MM;
}

inline double mil_to_nm(double mil) {
    return mil * MIL_TO_NM;
}

inline double nm_to_mil(double nm) {
    return nm * NM_TO_MIL;
}

} // 命名空间 Units

#endif // UNITS_H
