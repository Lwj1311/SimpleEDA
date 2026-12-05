cmake_minimum_required(VERSION 3.16)

set(VIEW_MANAGER_SRC
    ../view/canvas.cpp
    ../view/schematic_grid.cpp
    ../view/view_manager.cpp
    ../view/renderer.cpp
    status_bar_manager.cpp
)

set(TOOL_MANAGER_SRC
    tool_manager.cpp
    component_library.cpp
    editor_controller.cpp
    interactions/line_draw_action.cpp
    interactions/circle_draw_action.cpp
    interactions/arc_draw_action.cpp
    interactions/polyline_draw_action.cpp
    interactions/spline_draw_action.cpp
    interactions/point_draw_action.cpp
    interactions/rect_draw_action.cpp
    interactions/select_action.cpp
    interactions/place_component_action.cpp
    interactions/wire_draw_action.cpp
    interactions/net_label_action.cpp
    interactions/text_draw_action.cpp
    interactions/port_place_action.cpp
    interactions/bus_draw_action.cpp
)

set(DLG_SRC
    ../dialogs/component_library_panel.cpp
    ../dialogs/select_filter_panel.cpp
    ../dialogs/general_property_panel.cpp
    ../dialogs/viewport_property_panel.cpp
    ../dialogs/netlist_panel.cpp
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
    SARibbonBarLib
    common_lib
    nlohmann_json::nlohmann_json
    spdlog::spdlog
    SimpleEDA_headers
)

set_target_properties(SimpleEDA PROPERTIES
    CXX_EXTENSIONS OFF
    DEBUG_POSTFIX ${CMAKE_DEBUG_POSTFIX}
)

add_custom_command(TARGET SimpleEDA POST_BUILD
    COMMAND ${CMAKE_COMMAND}
        -Dsource="$<TARGET_FILE:SARibbonBarLib>"
        -Ddest="$<TARGET_FILE_DIR:SimpleEDA>"
        -P "${CMAKE_SOURCE_DIR}/cmake/copy_if_exists.cmake"
)
add_custom_command(TARGET SimpleEDA POST_BUILD
    COMMAND ${CMAKE_COMMAND}
        -Dsource="$<TARGET_FILE:common_lib>"
        -Ddest="$<TARGET_FILE_DIR:SimpleEDA>"
        -P "${CMAKE_SOURCE_DIR}/cmake/copy_if_exists.cmake"
)
