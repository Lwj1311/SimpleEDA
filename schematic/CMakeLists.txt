cmake_minimum_required(VERSION 3.16)

set(VIEW_MANAGER_SRC
    ../view/canvas.cpp
    ../view/schematic_grid.cpp
    ../view/view_manager.cpp
    ../view/renderer.cpp
    ../view/stroke_mesh.cpp
    status_bar_manager.cpp
)

set(TOOL_MANAGER_SRC
    tool_manager.cpp
    component_library.cpp
    editor_controller.cpp
    symbol_editor_model.cpp
    symbol_editor_window.cpp
    symbol_property_panel.cpp
    interactions/line_draw_action.cpp
    interactions/circle_draw_action.cpp
    interactions/arc_draw_action.cpp
    interactions/polyline_draw_action.cpp
    interactions/spline_draw_action.cpp
    interactions/point_draw_action.cpp
    interactions/pin_place_action.cpp
    interactions/rect_draw_action.cpp
    interactions/select_action.cpp
    interactions/place_component_action.cpp
    interactions/wire_draw_action.cpp
    interactions/net_label_action.cpp
    interactions/text_draw_action.cpp
    interactions/port_place_action.cpp
    interactions/sheet_symbol_place_action.cpp
    interactions/bus_draw_action.cpp
    interactions/no_connect_action.cpp
)

set(DLG_SRC
    ../dialogs/component_library_panel.cpp
    ../dialogs/select_filter_panel.cpp
    ../dialogs/general_property_panel.cpp
    ../dialogs/viewport_property_panel.cpp
    ../dialogs/netlist_panel.cpp
    ../dialogs/project_tree_model.cpp
    ../dialogs/project_tree_panel.cpp
    ../dialogs/hierarchy_tree_panel.cpp
    document_context.cpp
    document_manager.cpp
    panel_toggle_ball.cpp
)

add_executable(SimpleEDA
    ${VIEW_MANAGER_SRC}
    ../resource/resource.qrc
    ${TOOL_MANAGER_SRC}
    ${DLG_SRC}
    mainwindow.h
    mainwindow.cpp
    main.cpp
)

if(WIN32)
    set_target_properties(SimpleEDA PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

# Qt Advanced Docking System（ADS）：停靠面板框架，替代原 SARibbon。
# 预编译产物随项目放在 3rdlib/，根 CMakeLists 已将其注入 CMAKE_PREFIX_PATH 前缀。
if(NOT EXISTS "${CMAKE_SOURCE_DIR}/3rdlib/lib/cmake/qtadvanceddocking-qt6/qtadvanceddocking-qt6Config.cmake")
    message(FATAL_ERROR
        "未找到 ADS（Qt Advanced Docking System）预编译产物。\n"
        "请确保 3rdlib/ 下包含：\n"
        "  bin/qtadvanceddocking-qt6*.dll\n"
        "  include/qtadvanceddocking-qt6/\n"
        "  lib/qtadvanceddocking-qt6*.lib\n"
        "  lib/cmake/qtadvanceddocking-qt6/")
endif()
find_package(qtadvanceddocking-qt6 REQUIRED CONFIG)

target_include_directories(SimpleEDA PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/common
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(SimpleEDA PRIVATE
    eda_core
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::OpenGLWidgets
    OpenGL::GL
    common_lib
    nlohmann_json::nlohmann_json
    spdlog::spdlog
    SimpleEDA_headers
    ads::qtadvanceddocking-qt6
)

set_target_properties(SimpleEDA PROPERTIES
    CXX_EXTENSIONS OFF
    DEBUG_POSTFIX ${CMAKE_DEBUG_POSTFIX}
)

add_custom_command(TARGET SimpleEDA POST_BUILD
    COMMAND ${CMAKE_COMMAND}
        -Dsource="$<TARGET_FILE:common_lib>"
        -Ddest="$<TARGET_FILE_DIR:SimpleEDA>"
        -P "${CMAKE_SOURCE_DIR}/cmake/copy_if_exists.cmake"
)

# 部署 ADS 运行时 DLL 到可执行文件同级目录（按当前构建配置自动选择 debug/release）。
add_custom_command(TARGET SimpleEDA POST_BUILD
    COMMAND ${CMAKE_COMMAND}
        -Dsource="$<TARGET_FILE:ads::qtadvanceddocking-qt6>"
        -Ddest="$<TARGET_FILE_DIR:SimpleEDA>"
        -P "${CMAKE_SOURCE_DIR}/cmake/copy_if_exists.cmake"
)
