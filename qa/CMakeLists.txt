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
#  * Last Modified: 2026-02-01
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

add_executable( geometry_test 
                geom_tests/core_basic_types_test.cpp
                )

target_link_libraries(geometry_test PRIVATE 
    GTest::gtest_main 
    Eigen3::Eigen
)

add_test(NAME MyGeometryTest COMMAND geometry_test)

# ========== VIEW_ITEM 测试 ==========
add_executable( view_item_test
                items_tests/view_item_test.cpp
                ../eda/items/view_item.cpp
                ../eda/items/line_view_item.cpp
                ../eda/items/arc_view_item.cpp
                ../eda/items/text_view_item.cpp
                ../eda/items/pin_view_item.cpp
                ../eda/items/symbol_view_item.cpp
                ../eda/items/wire_view_item.cpp
                )

target_link_libraries(view_item_test PRIVATE 
    GTest::gtest_main 
    Eigen3::Eigen
)

add_test(NAME ViewItemTest COMMAND view_item_test)