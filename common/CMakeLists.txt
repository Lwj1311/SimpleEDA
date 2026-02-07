# /*
#  * CMakeLists.txt
#  *
#  * Author: Liu Weijian
#  * Date: 2026-02-01
#  * Email: lweijian210@gmail.com
#  *
#  * Description: CMake configuration file for common library, setting up
#  *              source files, dependencies, and build properties for the
#  *              common utility library used by SimpleEDA.
#  *
#  * Last Modified: 2026-02-01
#  * Last Modified By: Liu Weijian
#  *
#  * Copyright (c) 2026 SimpleEDA. All rights reserved.
#  */

cmake_minimum_required(VERSION 3.10)
project(common_lib VERSION 1.0.0 LANGUAGES CXX)


# # 查找spdlog库
# find_package(spdlog CONFIG REQUIRED)

# # 查找nlohmann_json库
# find_package(nlohmann_json CONFIG)
# # if(nlohmann_json_FOUND)
# #     message(STATUS "JSON FOUND at: ${nlohmann_json_DIR}")
# # else()
# #     message(WARNING "JSON NOT FOUND!")
# # endif()

# # 查找spdlog库
# find_package(spdlog CONFIG REQUIRED)

# # 3. 指定源文件
# set(LIB_HEADERS
#     "common_export.h"
#     "./settings/manager_setting.h"
# )
set(LIB_SOURCES
    # ./settings/manager_setting.cpp
    ./settings/config_back_end.cpp
    ./settings/config_convert.cpp
    ./log/log_manager.cpp
    ./utils/app_path.cpp
    ./settings/eda_json_settings.cpp
)

# 4. 添加库目标 (SHARED 表示生成 DLL 或 .so)
# add_library(common_lib SHARED ${LIB_HEADERS} ${LIB_SOURCES})

add_library(common_lib SHARED 
                        # ${LIB_HEADERS} 
                        ${LIB_SOURCES}
                        )

# 5. 定义编译宏 (关键步骤)
# PRIVATE 表示只有在编译本库时才会定义这个宏
# 这将触发 setting_export.h 中的 __declspec(dllexport)
target_compile_definitions(common_lib PRIVATE COMMON_LIB_EXPORTS)

# target_compile_definitions(common_lib PRIVATE 
#     EDA_PROJECT_ROOT="${GLOBAL_PROJECT_ROOT}"
# )
# message(STATUS "GLOBAL_PROJECT_ROOT in common_lib: ${GLOBAL_PROJECT_ROOT}")
# 6. 配置包含目录
target_include_directories(common_lib 
    PUBLIC 
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
)

# 7. 链接依赖库
target_link_libraries(common_lib PRIVATE
                        Qt${QT_VERSION_MAJOR}::Core 
                        Qt${QT_VERSION_MAJOR}::Gui 
                        Qt${QT_VERSION_MAJOR}::Widgets
                        spdlog::spdlog
                        )

# 8. 设置输出属性 (可选：在 Windows 上生成 .lib 文件)
# 对于多配置生成器（Visual Studio），使用生成器表达式 $<CONFIG>
# 对于单配置生成器（Ninja, Unix Makefiles），使用 CMAKE_BUILD_TYPE
if(CMAKE_CONFIGURATION_TYPES)
    # 多配置生成器（Visual Studio）
    set(OUTPUT_BIN_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>/bin")
    set(OUTPUT_LIB_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>/lib")
else()
    # 单配置生成器（Ninja, Unix Makefiles）
    set(OUTPUT_BIN_DIR "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}/bin")
    set(OUTPUT_LIB_DIR "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}/lib")
endif()

set_target_properties(common_lib PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
    RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_BIN_DIR}"
    # 为 Debug 和 Release 版本添加后缀，区分不同的构建配置
    DEBUG_POSTFIX "d"
    RELEASE_POSTFIX ""
)
