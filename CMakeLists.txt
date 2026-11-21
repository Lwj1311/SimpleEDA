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

project(SimpleEDA LANGUAGES CXX)


#强制指定，不然总是会报错
set(QT_EXECUTABLE_PATH "D:/Qt/6.10.2/msvc2022_64/bin")

set(QT_UIC_EXECUTABLE "${QT_EXECUTABLE_PATH}/uic.exe")
set(QT_RCC_EXECUTABLE "${QT_EXECUTABLE_PATH}/rcc.exe")
set(QT_MOC_EXECUTABLE "${QT_EXECUTABLE_PATH}/moc.exe")

# 告诉 CMake 不要自己去探测这些工具的可执行性，直接信任我给的路径
set(CMAKE_AUTOUIC_EXECUTABLE ${QT_UIC_EXECUTABLE})
set(CMAKE_AUTOMOC_EXECUTABLE ${QT_MOC_EXECUTABLE})
set(CMAKE_AUTORCC_EXECUTABLE ${QT_RCC_EXECUTABLE})

# 然后再执行你的自动化设置
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

set(PROJECT_VERSION_MAJOR 1)
set(PROJECT_VERSION_MINOR 0)
set(PROJECT_VERSION_PATCH 0)
set(PROJECT_VERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}")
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

# 编译SARibbon的示例程序
option(SARIBBON_BUILD_EXAMPLES "Build the SARibbon examples" OFF)

# if(WIN32)
#     option(INSTALL_IN_CURRENT_DIR "Install SimpleEDA in the current directory" ON   )
# else()
#     option(INSTALL_IN_CURRENT_DIR "Install SimpleEDA in the current directory" OFF  )
# endif() 

# 编译QA测试程序
option(QA_TESTS "Build the QA tests" OFF)

# 查找Qt库
set( SIMPLE_EDA_MIN_QT_VERSION 5.8 )
find_package(QT NAMES Qt6 Qt5  COMPONENTS Core  REQUIRED)
find_package(Qt${QT_VERSION_MAJOR} ${SIMPLE_EDA_MIN_QT_VERSION} COMPONENTS Core Gui Widgets OpenGLWidgets REQUIRED)
message(STATUS "current Qt version is Qt${QT_VERSION_MAJOR}.${QT_VERSION_MINOR}.${QT_VERSION_PATCH}")


set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# 查找OpenGL库
find_package(OpenGL REQUIRED)
message(STATUS "OpenGL found: ${OPENGL_FOUND}")

# 查找nlohmann_json库
find_package(nlohmann_json CONFIG)
if(nlohmann_json_FOUND)
    message(STATUS "JSON FOUND at: ${nlohmann_json_DIR}")
else()
    message(WARNING "JSON NOT FOUND!")
endif()

# 查找spdlog库
find_package(spdlog CONFIG REQUIRED)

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


# 检测平台架构
if("${CMAKE_SIZEOF_VOID_P}" STREQUAL "4")
    set(SARIBBON_PLATFORM "x86")
else()
    set(SARIBBON_PLATFORM "x64")
endif()



# 添加SARibbonBar库
# add_library(SARibbonBarLib UNKNOWN IMPORTED)
# set_target_properties(SARibbonBarLib PROPERTIES
#     IMPORTED_LOCATION "${CMAKE_SOURCE_DIR}/3rdlib/lib/Debug/SARibbonBar${CMAKE_BUILD_POSTFIX}.lib"
#     INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/3rdlib/include/SARibbonBar"
#     BIN_DLL_LOCATION "${CMAKE_SOURCE_DIR}/3rdlib/bin/SARibbonBar${CMAKE_BUILD_POSTFIX}.dll"
# )
add_library(SARibbonBarLib SHARED IMPORTED) # 改为 SHARED

set_target_properties(SARibbonBarLib PROPERTIES

    # ========== Debug 模式属性 ==========
    # 导入库 (.lib) 应该设置在 IMPLIB 属性上
    IMPORTED_IMPLIB_DEBUG "${CMAKE_SOURCE_DIR}/3rdlib/lib/Debug/SARibbonBar${CMAKE_BUILD_POSTFIX}.lib"
    # 运行库 (.dll) 应该设置在 LOCATION 属性上
    IMPORTED_LOCATION_DEBUG "${CMAKE_SOURCE_DIR}/3rdlib/bin/SARibbonBar${CMAKE_BUILD_POSTFIX}.dll"

    # ========== Release 模式属性 ==========
    # 导入库 (.lib)（Release 通常无 build postfix，若有可保留 ${CMAKE_BUILD_POSTFIX}）
    IMPORTED_IMPLIB_RELEASE "${CMAKE_SOURCE_DIR}/3rdlib/lib/Release/SARibbonBar${CMAKE_BUILD_POSTFIX}.lib"
    # 运行库 (.dll) 在 Release 下的路径（确保 $<TARGET_FILE:SARibbonBarLib> 在 Release 可用）
    IMPORTED_LOCATION_RELEASE "${CMAKE_SOURCE_DIR}/3rdlib/bin/SARibbonBar${CMAKE_BUILD_POSTFIX}.dll"
    
    
    
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/3rdlib/include/SARibbonBar"
)

# Expose SARibbonBar DLL path as an INTERFACE property so consumers
# (examples or other targets) can query the exported DLL path if desired.
set_target_properties(SARibbonBarLib PROPERTIES
    INTERFACE_SARIBBON_DLL "$<TARGET_FILE:SARibbonBarLib>"
)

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
add_subdirectory(common)

# 添加EDA主程序子目录
add_subdirectory(schematic)


# 编译SARibbon的示例程序
message(STATUS "SARIBBON_BUILD_EXAMPLES: ${SARIBBON_BUILD_EXAMPLES}")
if(SARIBBON_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# 编译QA测试程序
message(STATUS "QA_TESTS: ${QA_TESTS}")
if(QA_TESTS)
    include(CTest)
    enable_testing()
    add_subdirectory(qa)
endif()





