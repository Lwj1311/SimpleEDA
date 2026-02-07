/*
 * app_path.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-01
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of APP_PATH class for SimpleEDA project,
 *              providing static methods to retrieve various application paths
 *              and setup logging environment.
 *
 * Last Modified: 2026-02-01
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "APP_PATH.h"
#include "../log/log_manager.h"
#include <QDir>
#include <QDateTime>
#include <QStandardPaths>
#include <QCoreApplication>


QString APP_PATH::get_root() {
    // 检查是否定义了 DEBUG 宏（通常由 CMake 在 Debug 模式下自动定义）
#ifdef _DEBUG
    // Debug 模式：使用你本地的开发路径，方便调试时查看日志
    return "d:/Code/github/SimpleEDA";
#else
    // Release 模式：动态获取 exe 所在的目录
    // 例如：C:/Program Files/SimpleEDA/bin/ -> 返回 C:/Program Files/SimpleEDA
    QString app_dir = QCoreApplication::applicationDirPath();
    QDir dir(app_dir);
    
    // 如果你的 exe 在 bin 目录下，通常需要回退到上一级作为根目录
    if (dir.dirName().toLower() == "bin") {
        dir.cdUp();
    }
    return dir.absolutePath();
#endif
}

QString APP_PATH::get_log_dir() {
    return get_root() + "/log";
}

QString APP_PATH::get_log_file() {
    // 提取日期：yyyy-MM-dd
    // QString date = QDateTime::currentDateTime().toString("yyyy-MM-dd");
    return get_log_dir() + "/eda_debug.log";
}

QString APP_PATH::get_config_file() {
    QString temp_path = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QString config_path = temp_path + QDir::separator() + "simple_eda_config.json";
    return config_path;
}

void APP_PATH::setup_log() {
    QString log_dir = get_log_dir();
    QDir dir(log_dir);
    
    // 确保 log 目录存在
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    // 初始化 LOG_MANAGER
    // toLocal8Bit().constData() 转换为 std::string 兼容的 char*
    LOG_MANAGER::instance().init(get_log_file().toLocal8Bit().constData());
}