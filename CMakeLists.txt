# /*
#  * CMakeLists.txt
#  *
#  * Author: Liu Weijian
#  * Date: 2026-02-01
#  * Email: lweijian210@gmail.com
#  *
#  * Description: Main CMake configuration file for SimpleEDA project,
#  *              setting up project version, C++ standard, dependencies,
#  *              and subdirectory configurations.
#  *
#  * Last Modified: 2026-02-07
#  * Last Modified By: Liu Weijian
#  *
#  * Copyright (c) 2026 SimpleEDA. All rights reserved.
#  */

cmake_minimum_required(VERSION 3.16)

project(SimpleEDA VERSION 1.0.0 LANGUAGES CXX)

# 显式读取工具链变量，避免重复配置时 CMake 报 “Manually-specified variables were not used”
if(CMAKE_TOOLCHAIN_FILE)
    message(STATUS "Using toolchain file: ${CMAKE_TOOLCHAIN_FILE}")
endif()

include(CTest)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

message(STATUS "Configuring SimpleEDA ${PROJECT_VERSION}")

# 1. 设置 C++ 标准
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 默认构建类型（针对单配置生成器）
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Choose the type of build." FORCE)
endif()

add_definitions(-DNOMINMAX)

# 源码统一按 UTF-8 解析，避免 MSVC 在无 BOM 时按本地代码页误读中文注释导致换行被吞
if(MSVC)
    add_compile_options(/utf-8)
endif()

# if(WIN32)
#     option(INSTALL_IN_CURRENT_DIR "Install SimpleEDA in the current directory" ON   )
# else()
#     option(INSTALL_IN_CURRENT_DIR "Install SimpleEDA in the current directory" OFF  )
# endif() 

# 查找Qt库
set(QT_VERSION_MAJOR 6)
find_package(Qt6 6.0 COMPONENTS Core Gui Widgets OpenGLWidgets REQUIRED)
message(STATUS "current Qt version is Qt${Qt6_VERSION}")


set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# 查找OpenGL库
find_package(OpenGL REQUIRED)
message(STATUS "OpenGL found: ${OPENGL_FOUND}")

find_package(nlohmann_json CONFIG REQUIRED)

# 查找spdlog库
find_package(spdlog CONFIG REQUIRED)

# 本仓库自带的第三方库（Qt Advanced Docking System 等）统一放在 3rdlib，
# 注入到 CMAKE_PREFIX_PATH 前缀，供子目录 find_package 定位其 CMake 配置包。
list(PREPEND CMAKE_PREFIX_PATH "${CMAKE_SOURCE_DIR}/3rdlib")

# ========== 设置输出目录：根据 Debug/Release 分别输出到不同子目录 ==========
# 对于多配置生成器（Visual Studio），使用生成器表达式 $<CONFIG>
# 对于单配置生成器（Ninja, Unix Makefiles），使用 CMAKE_BUILD_TYPE
if(CMAKE_CONFIGURATION_TYPES)
    # 多配置生成器（Visual Studio）
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/bin")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/lib")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/lib")
else()
    # 单配置生成器（Ninja, Unix Makefiles）
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}/bin")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}/lib")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}/lib")
endif()

# 设置不同编译模式下的后缀
set(CMAKE_DEBUG_POSTFIX "d" CACHE STRING "add a postfix, usually d on windows")
set(CMAKE_RELEASE_POSTFIX "" CACHE STRING "add a postfix, usually empty on windows")
set(CMAKE_RELWITHDEBINFO_POSTFIX "" CACHE STRING "add a postfix, usually empty on windows")
set(CMAKE_MINSIZEREL_POSTFIX "" CACHE STRING "add a postfix, usually empty on windows")

if(CMAKE_BUILD_TYPE MATCHES "Release")
    set(CMAKE_BUILD_POSTFIX "${CMAKE_RELEASE_POSTFIX}")
elseif (CMAKE_BUILD_TYPE MATCHES "MinSizeRel")
    set(CMAKE_BUILD_POSTFIX "${CMAKE_MINSIZEREL_POSTFIX}")
elseif(CMAKE_BUILD_TYPE MATCHES "RelWithDebInfo")
    set(CMAKE_BUILD_POSTFIX "${CMAKE_RELWITHDEBINFO_POSTFIX}")
elseif(CMAKE_BUILD_TYPE MATCHES "Debug")
    set(CMAKE_BUILD_POSTFIX "${CMAKE_DEBUG_POSTFIX}")
else()
    set(CMAKE_BUILD_POSTFIX "")
endif()

# 忽略MSVC的4819警告
if(MSVC)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /wd4819")
endif()


find_package(Eigen3 REQUIRED CONFIG)
# Create an INTERFACE target for project headers so subtargets can opt-in
# to the public include directory instead of using a global include_directories().
add_library(SimpleEDA_headers INTERFACE)
target_include_directories(SimpleEDA_headers INTERFACE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(SimpleEDA_headers INTERFACE 
    Eigen3::Eigen  # Eigen3 的命名空间目标（find_package 后自动生成）
)

# Optional alias so subprojects can use the canonical namespaced form
add_library(SimpleEDA::headers ALIAS SimpleEDA_headers)


# 添加子目录
add_subdirectory(core)
add_subdirectory(common)

# 添加EDA主程序子目录
add_subdirectory(schematic)


if(BUILD_TESTING)
    add_subdirectory(qa)
endif()





