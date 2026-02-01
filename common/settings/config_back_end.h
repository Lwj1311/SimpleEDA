#ifndef CONFIG_BACKEND_H
#define CONFIG_BACKEND_H

#include "../config/common_export.h"
#include <string>

class CONFIG_BACK_END {
public:
    // 将文件内容读取为字符串
    static std::string read_file_to_string(const std::string& file_path);
    
    // 将字符串写入文件
    static bool write_string_to_file(const std::string& file_path, const std::string& content);
};

#endif