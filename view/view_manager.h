/*
 * view_manager.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: ViewManager class for handling view operations like pan, zoom, and view transformations.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef VIEW_MANAGER_H
#define VIEW_MANAGER_H

#include "../include/core/core_basic_types.h"

namespace eda::graphics {

class VIEW_MANAGER {
public:
    explicit VIEW_MANAGER() : m_scale(1.0), m_offset(0, 0) {}

    // --- 核心矩阵获取 ---
    // 返回从 世界坐标 到 屏幕坐标 的变换矩阵
    MATRIX3D get_view_matrix() const {
        // 变换顺序：1. 缩放 -> 2. 平移 (Eigen 的乘法顺序是从右往左应用)
        Eigen::Transform<REAL, 2, Eigen::Affine> t;
        t = Eigen::Translation<REAL, 2>(m_offset) * Eigen::Scaling(m_scale);
        return t.matrix();
    }

    // 返回从 屏幕坐标 到 世界坐标 的变换矩阵 (逆矩阵)
    MATRIX3D get_inverse_view_matrix() const {
        return get_view_matrix().inverse();
    }

    // --- 坐标转换辅助函数 ---
    POINT2D screen_to_world(const POINT2D& screen_pt) const {
        // 计算齐次坐标的结果
        Eigen::Vector3<REAL> result = get_inverse_view_matrix() * screen_pt.homogeneous();
        // 转换回非齐次坐标
        return POINT2D(result.x() / result.z(), result.y() / result.z());
    }

    POINT2D world_to_screen(const POINT2D& world_pt) const {
        // 计算齐次坐标的结果
        Eigen::Vector3<REAL> result = get_view_matrix() * world_pt.homogeneous();
        // 转换回非齐次坐标
        return POINT2D(result.x() / result.z(), result.y() / result.z());
    }

    // --- 视图操作 ---
    void pan(const POINT2D& delta) {
        m_offset += delta;
    }

    // 以特定点为中心缩放 (例如鼠标所在位置)
    void zoom_at(const POINT2D& screen_pos, REAL factor) {
        // 1. 记录缩放前的世界坐标点
        POINT2D world_pt = screen_to_world(screen_pos);

        // 2. 更新缩放比例
        REAL new_scale = m_scale * factor;
        if (new_scale < m_min_scale || new_scale > m_max_scale) return;
        m_scale = new_scale;

        // 3. 关键：调整偏移量，使得 world_pt 在缩放后依然对应 screen_pos
        // 公式：screen_pos = m_scale * world_pt + m_offset
        m_offset = screen_pos - m_scale * world_pt;
    }

    void reset_view() {
        m_scale = 1.0;
        m_offset.setZero();
    }

    // View manipulation functions
    void zoom_in() {
        zoom_at(POINT2D(0, 0), 1.2);
    }

    void zoom_out() {
        zoom_at(POINT2D(0, 0), 0.8);
    }

    // Getter functions
    double get_scale() const {
        return m_scale;
    }

    POINT2D get_offset() const {
        return m_offset;
    }

    // Setter functions
    void set_scale(double scale) {
        if (scale >= m_min_scale && scale <= m_max_scale) {
            m_scale = scale;
        }
    }

    void set_offset(const POINT2D& offset) {
        m_offset = offset;
    }

private:
    REAL m_scale;
    POINT2D m_offset;

    const REAL m_min_scale = 0.01;
    const REAL m_max_scale = 100.0;
};

} // namespace eda::graphics

#endif // VIEW_MANAGER_H
