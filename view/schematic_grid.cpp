/*
 * grid.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of Grid class for EDA canvas grid rendering.
 *
 * Last Modified: 2026-02-08
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "schematic_grid.h"
#include "units.h"
#include <QDebug>

// Include OpenGL headers for rendering
#ifdef _WIN32
#include <windows.h>
#endif

#include <QScreen>
#include <QGuiApplication>

#include <GL/gl.h>
#include <QDebug>
SCHEMATIC_GRID::SCHEMATIC_GRID()
    : m_scale(1.0)
    , m_offset(POINT2D(0.0, 0.0))
    , m_view_matrix(MATRIX3D::Identity())
{
    QScreen *screen = QGuiApplication::primaryScreen();
    if (screen)
    {
        QRect screenGeometry = screen->geometry();
        m_screenSize.x() = screenGeometry.width();
        m_screenSize.y() = screenGeometry.height();
    }
    else
    {
        // Default values if no screen found
        m_screenSize.x() = 800;
        m_screenSize.y() = 600;
    }
}

SCHEMATIC_GRID::~SCHEMATIC_GRID()
{
}

void SCHEMATIC_GRID::set_scale(double scale)
{
    m_scale = scale;
}

void SCHEMATIC_GRID::set_offset(const POINT2D& offset)
{
    m_offset = offset;
}

void SCHEMATIC_GRID::set_view_matrix(const MATRIX3D& view_matrix)
{
    m_view_matrix = view_matrix;
}

void SCHEMATIC_GRID::draw() const
{
    // 保存当前的OpenGL状态
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    
    // 保存当前的矩阵状态
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    
    // 设置模型视图矩阵
    GLdouble m44[16] = {
        m_view_matrix(0,0), m_view_matrix(1,0), 0, m_view_matrix(2,0),
        m_view_matrix(0,1), m_view_matrix(1,1), 0, m_view_matrix(2,1),
        0,                0,                1, 0,
        m_view_matrix(0,2), m_view_matrix(1,2), 0, m_view_matrix(2,2)
    };
    glLoadMatrixd(m44);
    
    // 设置点大小和颜色
    glPointSize(2.0f);
    glColor3f(0.4f, 0.4f, 0.4f);
    
    // 禁用光照和纹理，确保点能够正确显示
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    
    // 从视图矩阵中提取缩放因子
    double scale = m_view_matrix(0, 0);
    
    // 计算网格大小
    double grid_size = 10; 
    // if (scale > 2.0) {
    //     grid_size = 50; 
    // } else if (scale < 0.5) {
    //     grid_size = 10; 
    // }
    
    // 计算可见范围
    double view_size = m_screenSize.x() / scale; // 以相对单位为单位，根据缩放比例计算
    // double half_view_size = view_size / 2.0;
    
    // 绘制精细网格点
    glBegin(GL_POINTS);
    for (double x = 0; x <= view_size; x += grid_size) {
        for (double y = 0; y <= view_size; y += grid_size)
        {
            glVertex2d(x, y);
        }
    }
    glEnd();
    
    // 绘制主网格点
    double major_grid_size = grid_size * 5.0;
    glPointSize(3.0f);
    glColor3f(0.2f, 0.2f, 0.2f);
    
    glBegin(GL_POINTS);
    for (double x = 0; x <= view_size; x += major_grid_size)
    {
        for (double y = 0; y <= view_size; y += major_grid_size)
        {
            glVertex2d(x, y);
        }
    }
    glEnd();
    
    // 恢复OpenGL状态
    glPopAttrib();
    
    // 恢复矩阵状态
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    
    // 检查OpenGL错误
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        qDebug() << "OpenGL error in grid draw:" << err;
    }
}

const RENDER_CONFIG* SCHEMATIC_GRID::get_render_config() const
{
    static auto& setting_manager = MANAGER_JSON_SETTING<EDA_CONFIG>::get_instance();
    EDA_CONFIG* config = setting_manager.get_config();
    if (config) {
        return &config->render;
    }
    return nullptr;
}

// double SCHEMATIC_GRID::calculate_grid_size() const
// {
//     const RENDER_CONFIG* config = get_render_config();
//     if (config) {
//         double grid_size_mm = config->grid_size_default;
//         if (m_scale > config->zoom_threshold_in) {
//             grid_size_mm = config->grid_size_zoom_in;
//         } else if (m_scale < config->zoom_threshold_out) {
//             grid_size_mm = config->grid_size_zoom_out;
//         }
//         // 将毫米转换为内部单位
//         return Units::mm_to_internal(grid_size_mm);
//     }
    
//     // Fallback to default values if config not available
//     double grid_size_mm = 0.5;  // 默认0.5mm，与RENDER_CONFIG中的grid_size_default一致
//     if (m_scale > 2.0) {
//         grid_size_mm = 0.1;  // 放大时0.1mm
//     } else if (m_scale < 0.5) {
//         grid_size_mm = 1.0;  // 缩小时1.0mm
//     }
//     // 将毫米转换为内部单位
//     return Units::mm_to_internal(grid_size_mm);
// }

// float SCHEMATIC_GRID::calculate_view_size() const
// {
//     // 视图大小以相对单位为单位（假设1单位=1mm），根据缩放比例计算
//     // 减小基础视图大小，确保网格点不会绘制到工具栏下方的区域
//     return 8.0f / m_scale;
// }
