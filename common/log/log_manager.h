/*
 * log_manager.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-01
 * Email: lweijian210@gmail.com
 *
 * Description: Logger manager class for SimpleEDA project, providing singleton
 *              logging functionality with different log levels and formatting capabilities.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef LOG_MANAGER_H
#define LOG_MANAGER_H

#include "../config/common_export.h"
#include <string>

class COMMON_EXPORT LOG_MANAGER {
public:
    static LOG_MANAGER& instance();

    void init(const std::string& log_file_name = "app_log.txt");
    void shutdown();

    // 核心接口：统一由这个函数处理格式化
    // level: 0-trace, 1-debug, 2-info, 3-warn, 4-error, 5-critical
    void log_message(int level, const std::string& formatted_msg);

private:
    LOG_MANAGER() = default;
    ~LOG_MANAGER();
};

// --- 优雅的宏实现：在宏内部完成格式化转发 ---
// 我们利用 std::string 和简单的包装函数，如果想完全屏蔽 fmt，可以引入一个辅助函数

#include <fmt/format.h> // 注意：如果这里包含，主程序仍需 fmt。
// 【真正优雅的方案】：在 DLL 内部处理格式化，如下：

namespace LOG_INTERNAL {
    // 这个模板函数会在主程序编译，但它只依赖 std::string 和 DLL 导出的 log_message
    template<typename... Args>
    void do_log(int level, const std::string& fmt_str, Args&&... args) {
        // 使用 fmt::vformat 可以在这里格式化，或者干脆传原始字符串
        // 为了彻底隔离，我们需要在 DLL 里导出一个格式化函数
        // 下面是最简单的做法：
        try {
                // Use fmt::runtime to force runtime-format overloads and avoid
                // MSVC selecting the compile-time basic_format_string overload
                // which requires a constexpr format string.
                std::string s = fmt::format(fmt::runtime(fmt_str), std::forward<Args>(args)...);
            LOG_MANAGER::instance().log_message(level, s);
        } catch (...) {}
    }
}

#define LOG_TRACE(...)    LOG_INTERNAL::do_log(0, __VA_ARGS__)
#define LOG_DEBUG(...)    LOG_INTERNAL::do_log(1, __VA_ARGS__)
#define LOG_INFO(...)     LOG_INTERNAL::do_log(2, __VA_ARGS__)
#define LOG_WARN(...)     LOG_INTERNAL::do_log(3, __VA_ARGS__)
#define LOG_ERROR(...)    LOG_INTERNAL::do_log(4, __VA_ARGS__)
#define LOG_CRITICAL(...) LOG_INTERNAL::do_log(5, __VA_ARGS__)

#endif