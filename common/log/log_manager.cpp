/*
 * log_manager.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-01
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of LOG_MANAGER class for SimpleEDA project,
 *              providing logging functionality with console and file sinks using spdlog library.
 *
 * Last Modified: 2026-02-01
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "log_manager.h"
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/daily_file_sink.h>

LOG_MANAGER& LOG_MANAGER::instance() {
    static LOG_MANAGER inst;
    return inst;
}

void LOG_MANAGER::log_message(int level, const std::string& formatted_msg) {
    // 映射级别并打印
    switch (level) {
        case 0: spdlog::trace(formatted_msg); break;
        case 1: spdlog::debug(formatted_msg); break;
        case 2: spdlog::info(formatted_msg); break;
        case 3: spdlog::warn(formatted_msg); break;
        case 4: spdlog::error(formatted_msg); break;
        case 5: spdlog::critical(formatted_msg); break;
    }
}

void LOG_MANAGER::init(const std::string& log_file_name) {
    try {
        // 1. 创建控制台输出槽 (Console Sink)
        auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
        console_sink->set_level(spdlog::level::trace);
        // 设置格式：[时间] [日志级别] [内容]
        console_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] %v");

        // 2. 创建文件输出槽 (Daily File Sink)
        // 参数说明：文件名, 每天 0 点 0 分滚动新文件
        auto file_sink = std::make_shared<spdlog::sinks::daily_file_sink_mt>(log_file_name, 0, 0);
        file_sink->set_level(spdlog::level::debug);
        file_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] %v");

        // 3. 组合 Sink 到一个 Logger
        std::vector<spdlog::sink_ptr> sinks { console_sink, file_sink };
        auto logger = std::make_shared<spdlog::logger>("EDA_LOGGER", sinks.begin(), sinks.end());

        // 4. 设置为全局默认 Logger
        spdlog::set_default_logger(logger);
        
        // 设置全局刷新策略：遇到 Error 时立即刷入硬盘，或者每 3 秒自动刷新一次
        spdlog::flush_on(spdlog::level::err);
        spdlog::flush_every(std::chrono::seconds(3));

        // 设置最低显示级别
        spdlog::set_level(spdlog::level::trace);

    } catch (const spdlog::spdlog_ex& ex) {
        // 如果初始化失败，至少能通过标准错误输出告知
        printf("Log initialization failed: %s\n", ex.what());
    }
}

void LOG_MANAGER::shutdown() { spdlog::shutdown(); }
LOG_MANAGER::~LOG_MANAGER() { shutdown(); }