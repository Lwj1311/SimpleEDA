/*
 * config_back_end.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-01
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of CONFIG_BACK_END class for SimpleEDA project,
 *              providing functions to read and write configuration files with logging.
 *
 * Last Modified: 2026-02-01
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "config_back_end.h"
#include <fstream>
#include <sstream>
#include "../log/log_manager.h"

std::string CONFIG_BACK_END::read_file_to_string(const std::string& file_path) {
    std::ifstream f(file_path);
    if (!f.is_open()) return "";
    std::stringstream ss;
    ss << f.rdbuf();
    LOG_DEBUG("Read file {} content: \n{}", file_path, ss.str());
    return ss.str();
}

bool CONFIG_BACK_END::write_string_to_file(const std::string& file_path, const std::string& content) {
    std::ofstream f(file_path);
    if (!f.is_open()) return false;
    f << content;
    f.close();
    LOG_DEBUG("Write file {} content: \n{}", file_path, content);
    return true;
}