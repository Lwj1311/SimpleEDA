/*
 * common_export.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-01
 * Email: lweijian210@gmail.com
 *
 * Description: Export definitions for common library, providing platform-specific
 *              export/import macros for shared library builds.
 *
 * Last Modified: 2026-02-01
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef COMMON_EXPORT_H
#define COMMON_EXPORT_H

// 这里的 COMMON_LIB_EXPORTS 应该在你的 CMakeLists.txt 中通过 
// target_compile_definitions(你的库名 PRIVATE COMMON_LIB_EXPORTS) 来定义
#if defined(_WIN32) || defined(__CYGWIN__)
    #ifdef COMMON_LIB_EXPORTS
        #define COMMON_EXPORT __declspec(dllexport)
    #else
        #define COMMON_EXPORT __declspec(dllimport)
    #endif
#else
    // Linux/macOS 平台：使用 GCC 的符号可见性属性
    #if __GNUC__ >= 4
        #define COMMON_EXPORT __attribute__ ((visibility ("default")))
    #else
        #define COMMON_EXPORT
    #endif
#endif

#endif // COMMON_EXPORT_H