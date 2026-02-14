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

#include "core/core_basic_types.h"

namespace eda::graphics {

class VIEW_MANAGER {
public:
    explicit VIEW_MANAGER();// : m_scale(1.0), m_offset(0, 0) {}

    // --- 核心矩阵获取 ---
    // 返回从 世界坐标 到 屏幕坐标 的变换矩阵
    MATRIX3D get_view_matrix() const;

    TRANSFORM2D get_view_transform() const;

    // 返回从 屏幕坐标 到 世界坐标 的变换矩阵 (逆矩阵)
    MATRIX3D get_inverse_view_matrix() const;

    // --- 坐标转换辅助函数 ---
    POINT2D screen_to_world(const POINT2D &screen_pt) const;

    POINT2D world_to_screen(const POINT2D &world_pt) const;

    // --- 视图操作 ---
    void pan(const POINT2D &delta);

    // 以特定点为中心缩放 (例如鼠标所在位置)
    void zoom_at(const POINT2D &screen_pos, REAL factor);

    // POINT2D world_to_screen_new(const POINT2D &world_pos, const TRANSFORM2D &view_matrix);

    void zoom_at_old(const POINT2D &screen_pos, REAL factor);

    void reset_view();

    // View manipulation functions
    void zoom_in(const POINT2D &screen_pos)
    {
        zoom_at(screen_pos, 1.2);
    }

    void zoom_out(const POINT2D &screen_pos)
    {
        zoom_at(screen_pos, 0.8);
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
    VECTOR2D m_offset;

    const REAL m_min_scale = 0.5;
    const REAL m_max_scale = 10.0;
};

} // namespace eda::graphics

#endif // VIEW_MANAGER_H
