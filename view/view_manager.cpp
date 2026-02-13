/*
 * view_manager.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of ViewManager class for handling view operations like pan, zoom, and view transformations.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "view_manager.h"
#include "log/log_manager.h"
#include <QString>

namespace eda::graphics {

// All methods are implemented in the header file
MATRIX3D VIEW_MANAGER::get_view_matrix() const
{
    // 变换顺序：1. 缩放 -> 2. 平移 (Eigen 的乘法顺序是从右往左应用)
    // TRANSFORM2D t;
    // t = TRANSLATION2D(m_offset) * Eigen::Scaling(m_scale);
    // // t = Eigen::Translation<REAL, 2>(m_offset) * Eigen::Scaling(m_scale);
    // return t.matrix();
    return get_view_transform().matrix();
}

TRANSFORM2D VIEW_MANAGER::get_view_transform() const
{
    return TRANSLATION2D(m_offset) * Eigen::Scaling(m_scale);
}

MATRIX3D VIEW_MANAGER::get_inverse_view_matrix() const
{
    return get_view_matrix().inverse();
}

// --- 坐标转换辅助函数 ---
POINT2D VIEW_MANAGER::screen_to_world(const POINT2D &screen_pt) const
{
    // 计算齐次坐标的结果
    Eigen::Vector3<REAL> result = get_inverse_view_matrix() * screen_pt.homogeneous();
    // 转换回非齐次坐标
    return POINT2D(result.x() / result.z(), result.y() / result.z());
}

POINT2D VIEW_MANAGER::world_to_screen(const POINT2D &world_pt) const
{
    // 计算齐次坐标的结果
    Eigen::Vector3<REAL> result = get_view_matrix() * world_pt.homogeneous();
    // 转换回非齐次坐标
    return POINT2D(result.x() / result.z(), result.y() / result.z());
}

void VIEW_MANAGER::pan(const POINT2D &delta)
{
    m_offset += delta;
}

void VIEW_MANAGER::zoom_at(const POINT2D &screen_pos, REAL factor)
{
    POINT2D world_pt = screen_to_world(screen_pos);
    LOG_INFO("world_pt : {:.2f} {:.2f}", world_pt.x(), world_pt.y());

    // 2. 计算新的缩放比例（原逻辑不变）
    // 从当前视图矩阵中提取缩放因子（假设视图矩阵仅包含缩放+平移）
    REAL current_scale = get_view_transform().linear().diagonal().x(); // 提取x方向缩放（均匀缩放时x/y一致）
    REAL new_scale = current_scale * factor;
    if (new_scale < m_min_scale || new_scale > m_max_scale)
        return;

    // 3. 构建「绕world_pt缩放」的变换矩阵（核心）
    // 逻辑：屏幕坐标 = 新视图矩阵 * 世界坐标
    // 要求：新视图矩阵 * world_pt = screen_pos
    // 推导：新视图矩阵 = 平移(screen_pos) * 缩放(new_scale) * 平移(-world_pt)
    TRANSFORM2D zoom_transform =
        TRANSLATION2D(screen_pos) * // 步骤3：平移到目标屏幕位置
        Eigen::Scaling(new_scale) * // 步骤2：应用新缩放
        TRANSLATION2D(-world_pt);   // 步骤1：平移world_pt到原点

    m_scale = zoom_transform.linear().diagonal().x();
    m_offset = zoom_transform.translation();
}

void VIEW_MANAGER::reset_view()
{
    m_scale = 1.0;
    m_offset.setZero();
}

} // namespace eda::graphics
