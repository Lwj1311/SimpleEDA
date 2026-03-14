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
#  * Last Modified: 2026-02-07
#  * Last Modified By: Liu Weijian
#  *
#  * Copyright (c) 2026 SimpleEDA. All rights reserved.
#  */

cmake_minimum_required(VERSION 3.16)



set( VIEW_MANAGER_SRC
        ../view/canvas.cpp
        ../view/schematic_grid.cpp
        ../view/view_manager.cpp
        ../view/renderer.cpp
        ../view/schematic_scene.cpp
        schematic_context.cpp
        status_bar_manager.cpp

        ../view/selection_manager.cpp
        # ../view/canvas_coroutine_manager.cpp

)

set( QRC_SRC
    ../resource/resource.qrc
)

set( TOOL_MANAGER_SRC
        tool_manager.cpp
        interactions/line_draw_action.cpp
        interactions/point_draw_action.cpp
        interactions/rect_draw_action.cpp
        interactions/select_action.cpp     
)

set( ITEMS_SRC
        items/line_view_item.cpp
        items/wire_view_item.cpp
        items/symbol_view_item.cpp
        items/pin_view_item.cpp
        items/text_view_item.cpp
        items/arc_view_item.cpp
        items/point_view_item.cpp
        items/view_item.cpp
        items/rect_view_item.cpp
)

set( DLG_SRC
        ../dialogs/select_filter_panel.cpp
        ../dialogs/general_property_panel.cpp
        ../dialogs/viewport_property_panel.cpp
)

add_executable(SimpleEDA
                    ${VIEW_MANAGER_SRC}
                    ${QRC_SRC}
                    ${TOOL_MANAGER_SRC}
                    ${ITEMS_SRC}
                    ${DLG_SRC}
                    mainwindow.h
                    mainwindow.cpp
                    main.cpp
)
if(WIN32)
    set_target_properties(SimpleEDA PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
endif()

# Add include directories for SimpleEDA
target_include_directories(SimpleEDA PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/common
)

target_link_libraries(SimpleEDA PUBLIC
                                       Qt${QT_VERSION_MAJOR}::Core 
                                       Qt${QT_VERSION_MAJOR}::Gui 
                                       Qt${QT_VERSION_MAJOR}::Widgets
                                       Qt${QT_VERSION_MAJOR}::OpenGLWidgets
                                       OpenGL::GL
                                       SARibbonBarLib
                                       common_lib
                                       nlohmann_json::nlohmann_json  # link nlohmann_json 这里不能删除，因为删除以后，会导致找不到json头文件
                                       #只有链接了，CMake 才会把 -I[vcpkg_path]/include 传给 cl.exe
                                       spdlog::spdlog
                                       SimpleEDA_headers
                                       )
                                           
message(STATUS "CMAKE_DEBUG_POSTFIX : ${CMAKE_DEBUG_POSTFIX}")
message(STATUS "CMAKE_BINARY_DIR : ${CMAKE_BINARY_DIR}")

# 设置输出目录：根据 Debug/Release 分别输出到不同子目录
if(CMAKE_CONFIGURATION_TYPES)
    # 多配置生成器（Visual Studio）
    set(OUTPUT_BIN_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>/bin")
    set(OUTPUT_LIB_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>/lib")
else()
    # 单配置生成器（Ninja, Unix Makefiles）
    set(OUTPUT_BIN_DIR "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}/bin")
    set(OUTPUT_LIB_DIR "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}/lib")
endif()

set_target_properties(SimpleEDA PROPERTIES
    # AUTOMOC ON
    # AUTORCC ON
    # AUTOUIC ON
    CXX_EXTENSIONS OFF
    DEBUG_POSTFIX ${CMAKE_DEBUG_POSTFIX}
    EXPORT_NAME UseNativeFrameExample
    ARCHIVE_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
    RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_BIN_DIR}"
)



add_custom_command(TARGET SimpleEDA POST_BUILD
    COMMENT "Copying SARibbonBar.dll to output directory (checked)..."
    COMMAND ${CMAKE_COMMAND} -Dsource="$<TARGET_FILE:SARibbonBarLib>" -Ddest="$<TARGET_FILE_DIR:SimpleEDA>" -P "${CMAKE_SOURCE_DIR}/cmake/copy_if_exists.cmake"
)