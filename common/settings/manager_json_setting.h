/*
 * manager_json_setting.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-01
 * Email: lweijian210@gmail.com
 *
 * Description: Template-based JSON setting manager for SimpleEDA project,
 *              providing generic functionality to read and write configuration
 *              objects to JSON files.
 *
 * Last Modified: 2026-02-01
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef MANAGER_SETTING_H
#define MANAGER_SETTING_H

#include "./config/common_export.h"
#include "config_back_end.h"
#include "../log/log_manager.h"
#include "config_convert.h"
#include <memory>
#include <type_traits>
#include <string>
// 注意：这里完全没有 json 的头文件或前置声明

template<typename T>
class MANAGER_JSON_SETTING {
    static_assert(!std::is_pointer_v<T>, "T must be object");
    static_assert(std::is_class_v<T>, "T must be class");

public:
    static MANAGER_JSON_SETTING<T>& get_instance() {
        static MANAGER_JSON_SETTING<T> instance;
        return instance;
    }

    bool read_json_config(const std::string& filePath) {
        m_filePath = filePath;
        std::string content = CONFIG_BACK_END::read_file_to_string(filePath);

        if (content.empty()) {
            m_configData = std::make_unique<T>();
            write_json_config();
            return false;
        }

        try {
            // 这里我们依然需要一种方式把 string 转成 T
            // 由于不想在头文件包含 json，我们调用一个“转换中转站”
            m_configData = std::make_unique<T>();
            CONFIG_CONVERTER::from_string(content, *m_configData);
            return true;
        } catch (...) {
            m_configData = std::make_unique<T>();
            return false;
        }
    }

    bool write_json_config() {
        if (!m_configData || m_filePath.empty()) return false;
        
        // 将对象 T 转换为字符串
        std::string content = CONFIG_CONVERTER::to_string(*m_configData);
        return CONFIG_BACK_END::write_string_to_file(m_filePath, content);
    }

    T* get_config() { return m_configData.get(); }

private:
    MANAGER_JSON_SETTING() = default;
    std::unique_ptr<T> m_configData;
    std::string m_filePath;
};
#endif