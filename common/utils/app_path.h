#ifndef APP_PATH_H
#define APP_PATH_H

#include "./config/common_export.h"
#include <QString>

/**
 * @brief 全局路径管理静态类
 * 类名全大写，函数名小写
 */
class COMMON_EXPORT APP_PATH {
public:
    // 初始化日志环境
    static void setup_log();

    // 获取项目根目录 (D:/SimpleEDA)
    static QString get_root();

    // 获取日志文件夹路径 (D:/SimpleEDA/log)
    static QString get_log_dir();

    // 获取带日期的日志文件完整路径
    static QString get_log_file();
    
    // 获取配置文件路径
    static QString get_config_file();
};

#endif