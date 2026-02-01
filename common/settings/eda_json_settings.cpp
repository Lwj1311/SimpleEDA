/*
 * eda_json_settings.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-01
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of EDA_JSON_SETTINGS class for SimpleEDA project,
 *              providing access to EDA configuration with save/load functionality
 *              using the template-based MANAGER_JSON_SETTING.
 *
 * Last Modified: 2026-02-01
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "eda_json_settings.h"
#include "manager_json_setting.h"         // 内部引用
#include "../config/general_property.h" // 内部引用
#include "utils/app_path.h"       // 使用我们之前写的路径管理器

// 内部实现：利用模板单例
using SETTING_IMPL = MANAGER_JSON_SETTING<EDA_CONFIG>;

EDA_CONFIG* EDA_JSON_SETTINGS::get_eda_config() {
    return SETTING_IMPL::get_instance().get_config();
}

bool EDA_JSON_SETTINGS::load() {
    return SETTING_IMPL::get_instance().read_json_config(
        APP_PATH::get_config_file().toStdString()
    );
}

bool EDA_JSON_SETTINGS::save() {
    return SETTING_IMPL::get_instance().write_json_config();
}