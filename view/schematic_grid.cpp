/*
 * grid.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of Grid class for EDA canvas grid rendering.
 *
 * Last Modified: 2026-02-07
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

#include <GL/gl.h>
#include <QDebug>
SCHEMATIC_GRID::SCHEMATIC_GRID()
    : m_scale(1.0)
    , m_offset(POINT2D(0.0, 0.0))
{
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

void SCHEMATIC_GRID::draw() const
{
    // 保存当前的OpenGL状态
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    
    // 设置点大小和颜色
    glPointSize(2.0f);
    glColor3f(0.4f, 0.4f, 0.4f);
    
    // 禁用光照和纹理，确保点能够正确显示
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    
    // 计算网格大小
    double grid_size = calculate_grid_size();
    
    // 计算可见范围 - 使用足够大的固定大小，确保在任何窗口大小下都能覆盖整个画布
    // 使用物理单位（mm）进行计算，然后在渲染时直接使用
    float view_size_mm = 100.0f; // 100mm的可见范围
    float half_view_size_mm = view_size_mm / 2.0f;
    
    // 将网格大小从内部单位转换回物理单位（mm）
    double grid_size_mm = Units::internal_to_mm(grid_size);
    
    // 计算网格原点，确保网格点对齐
    float origin_x = 0.0f;
    float origin_y = 0.0f;
    
    // 绘制精细网格点
    glBegin(GL_POINTS);
    for (float x = -half_view_size_mm + origin_x; x <= half_view_size_mm; x += grid_size_mm) {
        for (float y = -half_view_size_mm + origin_y; y <= half_view_size_mm; y += grid_size_mm) {
            glVertex2f(x, y);
        }
    }
    glEnd();
    
    // 绘制主网格点
    double major_grid_size_mm = grid_size_mm * 5.0;
    glPointSize(3.0f);
    glColor3f(0.2f, 0.2f, 0.2f);
    
    glBegin(GL_POINTS);
    for (float x = -half_view_size_mm + origin_x; x <= half_view_size_mm; x += major_grid_size_mm) {
        for (float y = -half_view_size_mm + origin_y; y <= half_view_size_mm; y += major_grid_size_mm) {
            glVertex2f(x, y);
        }
    }
    glEnd();
    
    // 恢复OpenGL状态
    glPopAttrib();
    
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

double SCHEMATIC_GRID::calculate_grid_size() const
{
    const RENDER_CONFIG* config = get_render_config();
    if (config) {
        double grid_size_mm = config->grid_size_default;
        if (m_scale > config->zoom_threshold_in) {
            grid_size_mm = config->grid_size_zoom_in;
        } else if (m_scale < config->zoom_threshold_out) {
            grid_size_mm = config->grid_size_zoom_out;
        }
        // 将毫米转换为内部单位
        return Units::mm_to_internal(grid_size_mm);
    }
    
    // Fallback to default values if config not available
    double grid_size_mm = 0.5;  // 默认0.5mm，与RENDER_CONFIG中的grid_size_default一致
    if (m_scale > 2.0) {
        grid_size_mm = 0.1;  // 放大时0.1mm
    } else if (m_scale < 0.5) {
        grid_size_mm = 1.0;  // 缩小时1.0mm
    }
    // 将毫米转换为内部单位
    return Units::mm_to_internal(grid_size_mm);
}

float SCHEMATIC_GRID::calculate_view_size() const
{
    // 视图大小以相对单位为单位（假设1单位=1mm），根据缩放比例计算
    // 减小基础视图大小，确保网格点不会绘制到工具栏下方的区域
    return 8.0f / m_scale;
}
