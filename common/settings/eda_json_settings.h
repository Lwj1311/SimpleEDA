/*
 * eda_json_settings.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-01
 * Email: lweijian210@gmail.com
 *
 * Description: JSON settings manager for SimpleEDA project, providing
 *              access to EDA configuration with save/load functionality.
 *
 * Last Modified: 2026-02-01
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef EDA_SETTINGS_H
#define EDA_SETTINGS_H

#include "./config/common_export.h"

// 前置声明，不包含头文件
struct EDA_CONFIG;

/**
 * @brief 对外暴露的设置访问器
 * 它隐藏了 MANAGER_JSON_SETTING 的模板细节
 */
class COMMON_EXPORT EDA_JSON_SETTINGS {
public:
    // 获取配置单例的引用
    static EDA_CONFIG* get_eda_config();
    
    // 保存配置
    static bool save();
    
    // 加载配置
    static bool load();
};

#endif