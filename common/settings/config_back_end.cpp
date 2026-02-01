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