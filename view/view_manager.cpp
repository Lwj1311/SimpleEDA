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
#include <QScreen>
#include <QGuiApplication>
namespace eda::graphics {

VIEW_MANAGER::VIEW_MANAGER() : 
                    m_scale(1.0)
{
    POINT2D screenSize;
    QScreen *screen = QGuiApplication::primaryScreen();
    QRect screenGeometry = screen->geometry();
    screenSize.x() = screenGeometry.width();
    screenSize.y() = screenGeometry.height();

    m_offset.x() =  screenSize.x() / 2;
    m_offset.y() =  screenSize.y() / 2;
}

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

// POINT2D VIEW_MANAGER::screen_to_world(const POINT2D &screen_pos) const
// {
//     // 强制双精度计算
//     using Scalar = double;
//     Eigen::Vector2d screen_vec(screen_pos.x(), screen_pos.y());
//     // 视图矩阵的逆矩阵（双精度）
//     TRANSFORM2D view = get_view_transform();
//     Eigen::Transform<Scalar, 2, Eigen::Affine> view_d;
//     view_d.matrix() = view.matrix().cast<Scalar>();
//     Eigen::Transform<Scalar, 2, Eigen::Affine> view_inv = view_d.inverse();
//     // 屏幕→世界（双精度转换）
//     Eigen::Vector2d world_vec = view_inv * screen_vec;
//     // 四舍五入减少误差
//     return POINT2D(
//         static_cast<REAL>(std::round(world_vec.x() * 1000) / 1000),
//         static_cast<REAL>(std::round(world_vec.y() * 1000) / 1000)
//     );
// }

// // --- 坐标转换辅助函数 ---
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
    // 1. 记录缩放前：鼠标当前指向的世界坐标 (关键)
    POINT2D world_pt = screen_to_world(screen_pos);

    // 2. 计算并限制新的缩放比例
    REAL new_scale = m_scale * factor;
    if (new_scale < m_min_scale || new_scale > m_max_scale)
        return;
    
    m_scale = new_scale;

    // 3. 核心：重新计算 m_offset
    // 我们的目标是满足：screen_pos = world_pt * m_scale + m_offset
    // 所以：m_offset = screen_pos - world_pt * m_scale
    
    // 注意：这里的计算直接决定了“视觉中心”是否偏移
    m_offset.x() = screen_pos.x() - world_pt.x() * m_scale;
    m_offset.y() = screen_pos.y() - world_pt.y() * m_scale;

    LOG_INFO("Zoom: factor={:.2f}, new_scale={:.4f}, offset=({:.2f}, {:.2f})", 
             factor, m_scale, m_offset.x(), m_offset.y());
}


void VIEW_MANAGER::reset_view()
{
    m_scale = 1.0;
    // m_offset.setZero();

    //
    POINT2D screenSize;
    QScreen *screen = QGuiApplication::primaryScreen();
    QRect screenGeometry = screen->geometry();
    screenSize.x() = screenGeometry.width();
    screenSize.y() = screenGeometry.height();

    m_offset.x() =  screenSize.x() / 2;
    m_offset.y() =  screenSize.y() / 2;

}

} // namespace eda::graphics
