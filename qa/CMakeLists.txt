include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

find_package(Eigen3 REQUIRED)

enable_testing()

add_executable(geometry_test geom_tests/geometry_test.cpp)
target_link_libraries(geometry_test PRIVATE 
    GTest::gtest_main 
    Eigen3::Eigen
)

add_test(NAME MyGeometryTest COMMAND geometry_test)