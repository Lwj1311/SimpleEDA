/*
 * general_property.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-01
 * Email: lweijian210@gmail.com
 *
 * Description: Defines general configuration structures for SimpleEDA project,
 *              including global settings, render view settings, design rules,
 *              and shortcut configurations.
 *
 * Last Modified: 2026-02-01
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef GENERAL_PROPERTY_H
#define GENERAL_PROPERTY_H
#include <nlohmann/json.hpp>
#include <string>
#include <map>
#include <vector>

// --- 模块 1: 全局设置 ---
struct GENERAL_CONFIG {
    std::string theme = "Dark";             // 默认深色主题
    std::string language = "en_US";         // 默认语言
    int auto_save_intervals = 600;            // 自动保存间隔（秒）
    std::string workspace_path = "./projects";

    NLOHMANN_DEFINE_TYPE_INTRUSIVE(GENERAL_CONFIG, theme, language, auto_save_intervals, workspace_path)
};

// --- 模块 2: 渲染视图设置 ---
struct RENDER_CONFIG {
    std::string background_color = "blue";        // 背景色
    bool grid_visible = true;                // 显示网格
    bool grid_snap = true;                   // 网格吸附
    double grid_size_mil = 100.0;             // 网格间距 (mil)
    double grid_size_mm = 0.5;               // 网格间距 (mm)
    double grid_size_default = 0.5;           // 默认网格大小 (mm)
    double grid_size_zoom_in = 0.1;           // 放大时的网格大小 (mm)
    double grid_size_zoom_out = 1.0;          // 缩小时的网格大小 (mm)
    double zoom_threshold_in = 2.0;           // 放大阈值
    double zoom_threshold_out = 0.5;          // 缩小阈值
    bool anti_aliasing = true;               // 抗锯齿

    NLOHMANN_DEFINE_TYPE_INTRUSIVE(RENDER_CONFIG, background_color, grid_visible, grid_snap, grid_size_mil, grid_size_mm, grid_size_default, grid_size_zoom_in, grid_size_zoom_out, zoom_threshold_in, zoom_threshold_out, anti_aliasing)
};

// --- 模块 3: 设计规则 (DRC) ---
struct DESIGN_RULE_CONFIG {
    double min_trace_width_mil = 10.0;         // 最小线宽
    double min_clearance_mil = 10.0;          // 最小间距
    double via_diameter_mil = 30.0;           // 过孔直径
    double via_drill_mil = 15.0;              // 过孔钻孔大小

    NLOHMANN_DEFINE_TYPE_INTRUSIVE(DESIGN_RULE_CONFIG, min_trace_width_mil, min_clearance_mil, via_diameter_mil, via_drill_mil)
};

// --- 模块 4: 快捷键设置 ---
struct SHORTCUT_CONFIG {
    // 使用 map 方便扩展和用户自定义
    std::map<std::string, std::string> key_map = {
        {"draw_track", "W"},
        {"place_component", "A"},
        {"delete", "Delete"}
    };

    NLOHMANN_DEFINE_TYPE_INTRUSIVE(SHORTCUT_CONFIG, key_map)
};

// --- 总配置包装结构体 ---
struct EDA_CONFIG {
    GENERAL_CONFIG general;
    RENDER_CONFIG render;
    DESIGN_RULE_CONFIG design_rules;
    SHORTCUT_CONFIG short_cuts;

    NLOHMANN_DEFINE_TYPE_INTRUSIVE(EDA_CONFIG, general, render, design_rules, short_cuts)
};


#endif