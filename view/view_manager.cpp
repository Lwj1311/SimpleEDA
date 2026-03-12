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

void VIEW_MANAGER::zoom_at_old(const POINT2D &screen_pos, REAL factor)
{
    LOG_INFO("screen_pos :  {:.2f} {:.2f}", screen_pos.x(), screen_pos.y());
    POINT2D world_pt = screen_to_world(screen_pos);
    LOG_INFO("world_pt : {:.2f} {:.2f}", world_pt.x(), world_pt.y());

    // 2. 计算新的缩放比例（原逻辑不变）
    // 从当前视图矩阵中提取缩放因子（假设视图矩阵仅包含缩放+平移）
    REAL current_scale = get_view_transform().linear().diagonal().x(); // 提取x方向缩放（均匀缩放时x/y一致）
    LOG_INFO("current_scale : {:.2F}", current_scale);
    REAL new_scale = current_scale * factor;
    if (new_scale < m_min_scale || new_scale > m_max_scale)
        return;

    // 3. 构建「绕world_pt缩放」的变换矩阵（核心）

    TRANSFORM2D zoom_transform =
        TRANSLATION2D(world_pt) * 
        Eigen::Scaling(new_scale) * 
        TRANSLATION2D(-world_pt);


    m_scale = zoom_transform.linear().diagonal().x();
    LOG_INFO("m_scale : {:.2F}", m_scale);
    m_offset = zoom_transform.translation();
    LOG_INFO("m_offset : {:.2F} {:.2F}", m_offset.x(), m_offset.y());
}


// POINT2D VIEW_MANAGER::world_to_screen_new(const POINT2D &world_pos, const TRANSFORM2D &view_matrix)
// {
//     // 世界坐标 → 屏幕坐标：应用视图矩阵
//     Eigen::Vector2d world_vec(world_pos.x(), world_pos.y());
//     Eigen::Vector2d screen_vec = view_matrix * world_vec;
//     return POINT2D(screen_vec.x(), screen_vec.y());
// }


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

// void VIEW_MANAGER::zoom_at(const POINT2D &screen_pos, REAL factor)
// {
//     // 强制使用双精度浮点，减少精度损失（关键！）
//     using Scalar = double;
//     Eigen::Vector2d screen_pos_d(screen_pos.x(), screen_pos.y());

//     // 1. 屏幕→世界坐标（双精度计算，减少误差）
//     POINT2D world_pt = screen_to_world(screen_pos);
//     Eigen::Vector2d world_pt_d(world_pt.x(), world_pt.y());
//     LOG_INFO("screen_pos : {:.4f} {:.4f}, world_pt : {:.4f} {:.4f}",
//              screen_pos.x(), screen_pos.y(), world_pt.x(), world_pt.y());

//     // 2. 提取当前视图参数（双精度）
//     TRANSFORM2D current_view = get_view_transform();
//     Scalar current_scale = static_cast<Scalar>(current_view.linear().diagonal().x());
//     LOG_INFO("current_scale : {:.4f}", current_scale);

//     // 3. 计算新缩放值（限制范围）
//     Scalar new_scale = current_scale * static_cast<Scalar>(factor);
//     if (new_scale < static_cast<Scalar>(m_min_scale) || new_scale > static_cast<Scalar>(m_max_scale))
//         return;
//     Scalar scale_ratio = new_scale / current_scale;
//     LOG_INFO("scale_ratio : {:.4f}, new_scale : {:.4f}", scale_ratio, new_scale);

//     // 4. 核心优化1：绕点缩放的矩阵（双精度，强制顺序）
//     // 严格遵循：平移到原点 → 相对缩放 → 平移回原位置
//     Eigen::Transform<Scalar, 2, Eigen::Affine> zoom_transform;
//     zoom_transform = Eigen::Translation<Scalar, 2>(world_pt_d)
//                    * Eigen::Scaling(scale_ratio)
//                    * Eigen::Translation<Scalar, 2>(-world_pt_d);

//     // 5. 叠加原有视图矩阵（保留历史平移/缩放）
//     Eigen::Transform<Scalar, 2, Eigen::Affine> current_view_d;
//     current_view_d.matrix() = current_view.matrix().cast<Scalar>(); // 转双精度
//     Eigen::Transform<Scalar, 2, Eigen::Affine> new_view = current_view_d * zoom_transform;

//     // 6. 核心优化2：高精度计算平移偏差（误差补偿）
//     // 世界→屏幕坐标（双精度反向转换）
//     Eigen::Vector2d new_screen_pos_d = new_view * world_pt_d;
//     // 计算偏差（归一化到屏幕空间，避免高倍缩放放大误差）
//     Eigen::Vector2d delta_d = screen_pos_d - new_screen_pos_d;
//     // 核心：偏差仅作用于平移，不参与缩放（避免高倍放大偏差）
//     new_view = Eigen::Translation<Scalar, 2>(delta_d) * new_view;

//     // 7. 核心优化3：强制视图矩阵的“平移+缩放”顺序（关键！）
//     // 拆解视图矩阵为：纯平移 + 纯缩放（避免缩放污染平移）
//     Eigen::Vector2d final_translation = new_view.translation();
//     Eigen::Matrix2d final_linear = Eigen::Matrix2d::Identity() * new_scale;
//     // 重建视图矩阵：先平移，后缩放（严格顺序）
//     Eigen::Transform<Scalar, 2, Eigen::Affine> final_view;
//     final_view = Eigen::Translation<Scalar, 2>(final_translation) * Eigen::Scaling(new_scale);

//     // 8. 更新视图参数（转回原精度，四舍五入减少误差）
//     m_scale = static_cast<REAL>(new_scale);
//     m_offset = POINT2D(
//         static_cast<REAL>(std::round(final_view.translation().x() * 1000) / 1000), // 保留3位小数
//         static_cast<REAL>(std::round(final_view.translation().y() * 1000) / 1000)
//     );
//     LOG_INFO("m_scale : {:.4f}, m_offset : {:.4f} {:.4f}",
//              m_scale, m_offset.x(), m_offset.y());
// }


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
