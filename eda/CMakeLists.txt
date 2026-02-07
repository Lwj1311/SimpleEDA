# /*
#  * CMakeLists.txt
#  *
#  * Author: Liu Weijian
#  * Date: 2026-02-01
#  * Email: lweijian210@gmail.com
#  *
#  * Description: CMake configuration file for SimpleEDA application,
#  *              setting up the main executable, dependencies, and build properties.
#  *
#  * Last Modified: 2026-02-01
#  * Last Modified By: Liu Weijian
#  *
#  * Copyright (c) 2026 SimpleEDA. All rights reserved.
#  */

cmake_minimum_required(VERSION 3.16)

# find_package(nlohmann_json CONFIG REQUIRED)

add_executable(SimpleEDA
    mainwindow.h
    mainwindow.cpp
    main.cpp
)
if(WIN32)
    set_target_properties(SimpleEDA PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
endif()


target_link_libraries(SimpleEDA PUBLIC
                                       Qt${QT_VERSION_MAJOR}::Core 
                                       Qt${QT_VERSION_MAJOR}::Gui 
                                       Qt${QT_VERSION_MAJOR}::Widgets
                                       SARibbonBarLib
                                       common_lib
                                       nlohmann_json::nlohmann_json  # link nlohmann_json 这里不能删除，因为删除以后，会导致找不到json头文件
                                       #只有链接了，CMake 才会把 -I[vcpkg_path]/include 传给 cl.exe
                                       spdlog::spdlog
                                       )
                                           
message(STATUS "CMAKE_DEBUG_POSTFIX : ${CMAKE_DEBUG_POSTFIX}")
message(STATUS "CMAKE_BINARY_DIR : ${CMAKE_BINARY_DIR}")
set_target_properties(SimpleEDA PROPERTIES
    AUTOMOC ON
    AUTORCC ON
    AUTOUIC ON
    CXX_EXTENSIONS OFF
    DEBUG_POSTFIX ${CMAKE_DEBUG_POSTFIX}
    EXPORT_NAME UseNativeFrameExample
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)



add_custom_command(TARGET SimpleEDA POST_BUILD
    COMMENT "Copying SARibbonBar.dll to output directory (checked)..."
    COMMAND ${CMAKE_COMMAND} -Dsource="$<TARGET_FILE:SARibbonBarLib>" -Ddest="$<TARGET_FILE_DIR:SimpleEDA>" -P "${CMAKE_SOURCE_DIR}/cmake/copy_if_exists.cmake"
)