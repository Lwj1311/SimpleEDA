cmake_minimum_required(VERSION 3.16)

project(SimpleEDA VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 使用 vcpkg 工具链文件
set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_SOURCE_DIR}/vcpkg/scripts/buildsystems/vcpkg.cmake CACHE STRING "Vcpkg toolchain file")

# 查找依赖项
find_package(magic_enum REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(Eigen3 REQUIRED)

# 添加可执行文件
add_executable(SimpleEDA test_demo.cpp)

# 链接依赖项
target_link_libraries(SimpleEDA PRIVATE
    magic_enum::magic_enum
    nlohmann_json::nlohmann_json
    Eigen3::Eigen
)
