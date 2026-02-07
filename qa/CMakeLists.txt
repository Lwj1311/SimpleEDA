# /*
#  * CMakeLists.txt
#  *
#  * Author: Liu Weijian
#  * Date: 2026-02-01
#  * Email: lweijian210@gmail.com
#  *
#  * Description: CMake configuration file for QA tests, setting up
#  *              GoogleTest framework and geometry tests for SimpleEDA.
#  *
#  * Last Modified: 2026-02-07
#  * Last Modified By: Liu Weijian
#  *
#  * Copyright (c) 2026 SimpleEDA. All rights reserved.
#  */

#远程下载
# include(FetchContent)
# FetchContent_Declare(
#   googletest
#   URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
# )
# set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
# FetchContent_MakeAvailable(googletest)
# find_package(GTest CONFIG REQUIRED) 

#本地编译安装
# # 在 find_package 之前直接设置，优先级最高 
## Use prebuilt GoogleTest located in 3rdlib (headers in 3rdlib/include and libs in 3rdlib/lib/Debug)
#set(GTest_DIR "C:/Program Files (x86)/googletest-distribution/lib/cmake/GTest")
#find_package(GTest CONFIG REQUIRED) # 注意必须加上 CONFIG

# Import prebuilt GTest libraries from 3rdlib
add_library(GTest::gtest STATIC IMPORTED)
set_target_properties(GTest::gtest PROPERTIES
    IMPORTED_LOCATION_DEBUG "${CMAKE_CURRENT_LIST_DIR}/../3rdlib/lib/Debug/gtest.lib"
    IMPORTED_LOCATION_RELEASE "${CMAKE_CURRENT_LIST_DIR}/../3rdlib/lib/Release/gtest.lib"
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/../3rdlib/include/googletest-distribution/include"
)
add_library(GTest::gtest_main STATIC IMPORTED)
set_target_properties(GTest::gtest_main PROPERTIES
    IMPORTED_LOCATION_DEBUG "${CMAKE_CURRENT_LIST_DIR}/../3rdlib/lib/Debug/gtest_main.lib"
    IMPORTED_LOCATION_RELEASE "${CMAKE_CURRENT_LIST_DIR}/../3rdlib/lib/Release/gtest_main.lib"
    INTERFACE_LINK_LIBRARIES "GTest::gtest"
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/../3rdlib/include/googletest-distribution/include"
)

find_package(Eigen3 REQUIRED)

include(CTest)
enable_testing()

# ========== 设置输出目录：根据 Debug/Release 分别输出到不同子目录 ==========
if(CMAKE_CONFIGURATION_TYPES)
    # 多配置生成器（Visual Studio）
    set(OUTPUT_BIN_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>/bin")
    set(OUTPUT_LIB_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>/lib")
else()
    # 单配置生成器（Ninja, Unix Makefiles）
    set(OUTPUT_BIN_DIR "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}/bin")
    set(OUTPUT_LIB_DIR "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}/lib")
endif()

add_executable( geometry_test 
                geom_tests/core_basic_types_test.cpp
                )

set_target_properties(geometry_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_BIN_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
    ARCHIVE_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
)

target_link_libraries(geometry_test PRIVATE 
    GTest::gtest_main 
    Eigen3::Eigen
)

add_test(NAME MyGeometryTest COMMAND geometry_test)

# Ensure common_lib runtime DLL is available next to test executables
add_custom_command(TARGET geometry_test POST_BUILD
    COMMENT "Ensure common_lib.dll is next to geometry_test"
    COMMAND ${CMAKE_COMMAND} -Dsource="$<TARGET_FILE:common_lib>" -Ddest="$<TARGET_FILE_DIR:geometry_test>" -P "${CMAKE_SOURCE_DIR}/cmake/copy_if_exists.cmake"
)

# ========== VIEW_ITEM 测试 ==========
add_executable( view_item_test
                items_tests/view_item_test.cpp
                ../schematic/items/view_item.cpp
                ../schematic/items/line_view_item.cpp
                ../schematic/items/arc_view_item.cpp
                ../schematic/items/text_view_item.cpp
                ../schematic/items/pin_view_item.cpp
                ../schematic/items/symbol_view_item.cpp
                ../schematic/items/wire_view_item.cpp
                )

set_target_properties(view_item_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_BIN_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
    ARCHIVE_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
)

target_link_libraries(view_item_test PRIVATE 
    GTest::gtest_main 
    Eigen3::Eigen
)

# Ensure QA tests can see the project headers (replace previous global include_directories)
target_link_libraries(geometry_test PRIVATE SimpleEDA_headers)
target_link_libraries(view_item_test PRIVATE SimpleEDA_headers)

# Link common_lib so tests can use exported classes from common/
target_link_libraries(geometry_test PRIVATE common_lib)
target_link_libraries(view_item_test PRIVATE common_lib)

# Ensure fmt/spdlog includes are available when including common's headers in tests
target_link_libraries(geometry_test PRIVATE spdlog::spdlog)
target_link_libraries(view_item_test PRIVATE spdlog::spdlog)

add_test(NAME ViewItemTest COMMAND view_item_test)

add_custom_command(TARGET view_item_test POST_BUILD
    COMMENT "Ensure common_lib.dll is next to view_item_test"
    COMMAND ${CMAKE_COMMAND} -Dsource="$<TARGET_FILE:common_lib>" -Ddest="$<TARGET_FILE_DIR:view_item_test>" -P "${CMAKE_SOURCE_DIR}/cmake/copy_if_exists.cmake"
)

# ========== ACTIONS_MANAGER 测试 ==========
add_executable( actions_manager_test
                actions_tests/actions_manager_test.cpp
                )

set_target_properties(actions_manager_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_BIN_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
    ARCHIVE_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
)

find_package(Qt6 COMPONENTS Widgets REQUIRED)

if (NOT Qt6_FOUND)
    find_package(Qt5 COMPONENTS Widgets REQUIRED)
    if (NOT Qt5_FOUND)
        message(FATAL_ERROR "Qt5 or Qt6 not found")
    endif()
endif()

target_link_libraries(actions_manager_test PRIVATE 
    GTest::gtest_main 
    SimpleEDA_headers
    common_lib
    spdlog::spdlog
)

if (Qt6_FOUND)
    target_link_libraries(actions_manager_test PRIVATE Qt6::Widgets)
elseif (Qt5_FOUND)
    target_link_libraries(actions_manager_test PRIVATE Qt5::Widgets)
endif()

add_test(NAME ActionsManagerTest COMMAND actions_manager_test)

add_custom_command(TARGET actions_manager_test POST_BUILD
    COMMENT "Ensure common_lib.dll is next to actions_manager_test"
    COMMAND ${CMAKE_COMMAND} -Dsource="$<TARGET_FILE:common_lib>" -Ddest="$<TARGET_FILE_DIR:actions_manager_test>" -P "${CMAKE_SOURCE_DIR}/cmake/copy_if_exists.cmake"
)

# ========== EDA_JSON_SETTINGS 测试 ==========
add_executable( eda_json_settings_test
                common/eda_json_settings_test.cpp
                )

set_target_properties(eda_json_settings_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_BIN_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
    ARCHIVE_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
)

target_link_libraries(eda_json_settings_test PRIVATE 
    GTest::gtest_main 
    SimpleEDA_headers
    common_lib
    spdlog::spdlog
)

add_test(NAME EdaJsonSettingsTest COMMAND eda_json_settings_test)

add_custom_command(TARGET eda_json_settings_test POST_BUILD
    COMMENT "Ensure common_lib.dll is next to eda_json_settings_test"
    COMMAND ${CMAKE_COMMAND} -Dsource="$<TARGET_FILE:common_lib>" -Ddest="$<TARGET_FILE_DIR:eda_json_settings_test>" -P "${CMAKE_SOURCE_DIR}/cmake/copy_if_exists.cmake"
)