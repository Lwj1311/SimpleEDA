/*
 * config_convert.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-01
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of CONFIG_CONVERTER class for SimpleEDA project,
 *              providing template specializations for converting EDA_CONFIG objects
 *              to and from JSON strings.
 *
 * Last Modified: 2026-02-01
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "config_convert.h"
#include <nlohmann/json.hpp>
#include "../config/general_property.h" // 包含你的结构体定义

template<>
std::string CONFIG_CONVERTER::to_string<EDA_CONFIG>(const EDA_CONFIG& obj) {
    nlohmann::json j = obj; // 触发宏生成的 to_json
    return j.dump(4);
}

template<>
void CONFIG_CONVERTER::from_string<EDA_CONFIG>(const std::string& str, EDA_CONFIG& obj) {
    nlohmann::json j = nlohmann::json::parse(str);
    obj = j.get<EDA_CONFIG>(); // 触发宏生成的 from_json
}