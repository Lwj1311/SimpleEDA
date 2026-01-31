message(STATUS "Starting configuration of SimpleEDA...")
cmake_minimum_required(VERSION 3.16)

set(PROJECT_VERSION_MAJOR 1)
set(PROJECT_VERSION_MINOR 0)
set(PROJECT_VERSION_PATCH 0)
set(PROJECT_VERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}")
message(STATUS "Configuring SimpleEDA version ${PROJECT_VERSION}")


set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# project(SimpleEDA VERSION ${PROJECT_VERSION} DESCRIPTION "A simple EDA tool" LANGUAGES CXX)

option(SARIBBON_BUILD_EXAMPLES "Build the SARibbon examples" ON)

if(WIN32)
    option(INSTALL_IN_CURRENT_DIR "Install SimpleEDA in the current directory" ON   )
else()
    option(INSTALL_IN_CURRENT_DIR "Install SimpleEDA in the current directory" OFF  )
endif() 

set( SIMPLE_EDA_MIN_QT_VERSION 5.8 )
find_package(QT NAMES Qt6 Qt5  COMPONENTS Core  REQUIRED)
find_package(Qt${QT_VERSION_MAJOR} ${SIMPLE_EDA_MIN_QT_VERSION} COMPONENTS
Core 
Gui
Widgets

REQUIRED)


message(STATUS "current Qt version is Qt${QT_VERSION_MAJOR}.${QT_VERSION_MINOR}.${QT_VERSION_PATCH}")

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


if(MSVC)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /wd4819")
endif()

# 平台判断
if("${CMAKE_SIZEOF_VOID_P}" STREQUAL "4")
    set(SARIBBON_PLATFORM "x86")
else()
    set(SARIBBON_PLATFORM "x64")
endif()

message(STATUS "SARIBBON_BUILD_EXAMPLES: ${SARIBBON_BUILD_EXAMPLES}")
if(SARIBBON_BUILD_EXAMPLES)
    add_subdirectory(SARibbonExample)
endif()



# 查找依赖项
# find_package(magic_enum REQUIRED)
# find_package(nlohmann_json REQUIRED)
# find_package(Eigen3 REQUIRED)

# # 添加可执行文件
# add_executable(SimpleEDA test_demo.cpp)

# # 链接依赖项
# target_link_libraries(SimpleEDA PRIVATE
#     magic_enum::magic_enum
#     nlohmann_json::nlohmann_json
#     Eigen3::Eigen
# )






