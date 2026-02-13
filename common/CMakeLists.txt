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
#  * Last Modified: 2026-02-07
#  * Last Modified By: Liu Weijian
#  *
#  * Copyright (c) 2026 SimpleEDA. All rights reserved.
#  */

cmake_minimum_required(VERSION 3.10)
project(common_lib VERSION 1.0.0 LANGUAGES CXX)

# 1. Find Qt first (required for AUTOMOC)
find_package(Qt${QT_VERSION_MAJOR} COMPONENTS Core Gui Widgets REQUIRED)

# 2. Set source files
set(LIB_SOURCES
    # ./settings/manager_setting.cpp
    ./settings/config_back_end.cpp
    ./settings/config_convert.cpp
    ./log/log_manager.cpp
    ./utils/app_path.cpp
    ./settings/eda_json_settings.cpp
    ./actions/actions_manager.cpp
)

# 3. Add Qt header (critical for AUTOMOC to find it)
set(LIB_HEADERS
    ./actions/actions_manager.h
)

# 4. Add library target
# add_library(common_lib SHARED ${LIB_HEADERS} ${LIB_SOURCES})

add_library(common_lib SHARED 
                        ${LIB_HEADERS}
                        ${LIB_SOURCES}
                        )

# 5. Define compile macros
# PRIVATE means this macro is only defined when compiling this library
# This triggers __declspec(dllexport) in common_export.h
target_compile_definitions(common_lib PRIVATE COMMON_LIB_EXPORTS)

# target_compile_definitions(common_lib PRIVATE 
#     EDA_PROJECT_ROOT="${GLOBAL_PROJECT_ROOT}"
# )
# 6. Configure include directories
target_include_directories(common_lib 
    PUBLIC 
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

# 7. Set output directories
# For multi-config generators (Visual Studio), use generator expressions $<CONFIG>
# For single-config generators (Ninja, Unix Makefiles), use CMAKE_BUILD_TYPE
if(CMAKE_CONFIGURATION_TYPES)
    # Multi-config generator (Visual Studio)
    set(OUTPUT_BIN_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>/bin")
    set(OUTPUT_LIB_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>/lib")
else()
    # Single-config generator (Ninja, Unix Makefiles)
    set(OUTPUT_BIN_DIR "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}/bin")
    set(OUTPUT_LIB_DIR "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}/lib")
endif()

# 8. Set target properties

set_target_properties(common_lib PROPERTIES
    AUTOMOC ON
    AUTORCC ON
    AUTOUIC ON
    ARCHIVE_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
    RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_BIN_DIR}"
    # Add suffix to Debug and Release versions
    DEBUG_POSTFIX "d"
    RELEASE_POSTFIX ""
)

# 9. 链接依赖库

target_link_libraries(common_lib PRIVATE
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Widgets
    spdlog::spdlog
    SimpleEDA_headers
)
