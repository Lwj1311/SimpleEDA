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

# include(FetchContent)
# FetchContent_Declare(
#   googletest
#   URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
# )
# set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
# FetchContent_MakeAvailable(googletest)

# 在 find_package 之前直接设置，优先级最高
set(GTest_DIR "C:/Program Files (x86)/googletest-distribution/lib/cmake/GTest")
find_package(GTest CONFIG REQUIRED) # 注意必须加上 CONFIG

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