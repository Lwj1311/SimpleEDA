find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

add_executable(eda_core_tests
    core/component_library_json_test.cpp
    core/document_test.cpp
    core/scene_test.cpp
    core/commands_test.cpp
    core/schematic_json_test.cpp
    core/object_model_test.cpp
    core/type_contract_test.cpp
    core/shape_model_test.cpp
    core/symbol_library_test.cpp
    core/reference_unit_test.cpp
    core/document_check_test.cpp
    core/schematic_compat_test.cpp
    core/performance_index_test.cpp
    core/connectivity_test.cpp
    core/bom_test.cpp
    core/erc_test.cpp
    core/drc_test.cpp
    core/entity_extensions_test.cpp
    core/schematic_json_v2_test.cpp
    core/component_test.cpp
    core/project_json_test.cpp
    core/sheet_symbol_test.cpp
    core/hierarchy_test.cpp
    core/hierarchical_netlist_test.cpp
    core/hierarchy_reports_test.cpp
)
target_link_libraries(eda_core_tests PRIVATE eda_core GTest::gtest_main)
gtest_discover_tests(eda_core_tests DISCOVERY_TIMEOUT 60)

add_executable(eda_editor_tests
    editor_controller_test.cpp
    component_library_test.cpp
    snap_anchor_test.cpp
    symbol_editor_model_test.cpp
    pin_place_action_test.cpp
    select_action_test.cpp
    ../schematic/editor_controller.cpp
    ../schematic/tool_manager.cpp
    ../schematic/component_library.cpp
    ../schematic/symbol_editor_model.cpp
    ../schematic/interactions/line_draw_action.cpp
    ../schematic/interactions/circle_draw_action.cpp
    ../schematic/interactions/arc_draw_action.cpp
    ../schematic/interactions/polyline_draw_action.cpp
    ../schematic/interactions/spline_draw_action.cpp
    ../schematic/interactions/point_draw_action.cpp
    ../schematic/interactions/pin_place_action.cpp
    ../schematic/interactions/rect_draw_action.cpp
    ../schematic/interactions/select_action.cpp
    ../schematic/interactions/place_component_action.cpp
    ../schematic/interactions/wire_draw_action.cpp
    ../schematic/interactions/net_label_action.cpp
    ../schematic/interactions/text_draw_action.cpp
    ../schematic/interactions/port_place_action.cpp
    ../schematic/interactions/sheet_symbol_place_action.cpp
    ../schematic/interactions/bus_draw_action.cpp
    ../schematic/interactions/no_connect_action.cpp
)
target_include_directories(eda_editor_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/schematic
)
target_link_libraries(eda_editor_tests PRIVATE
    eda_core
    GTest::gtest
    Qt6::Core
    Qt6::Gui
)
gtest_discover_tests(eda_editor_tests DISCOVERY_TIMEOUT 60
    PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

add_executable(eda_view_tests
    view/canvas_drag_test.cpp
    view/canvas_symbol_mode_test.cpp
    view/stroke_mesh_test.cpp
    view/renderer_gap_probe_test.cpp
    view/symbol_property_panel_test.cpp
    view/view_manager_test.cpp
    view/document_manager_test.cpp
    dialogs/component_library_panel_test.cpp
    dialogs/general_property_panel_test.cpp
    dialogs/select_filter_panel_test.cpp
    dialogs/project_tree_panel_test.cpp
    ../dialogs/component_library_panel.cpp
    ../dialogs/general_property_panel.cpp
    ../dialogs/select_filter_panel.cpp
    ../dialogs/project_tree_model.cpp
    ../dialogs/project_tree_panel.cpp
    ../schematic/document_context.cpp
    ../schematic/document_manager.cpp
    ../view/canvas.cpp
    ../view/renderer.cpp
    ../view/stroke_mesh.cpp
    ../view/schematic_grid.cpp
    ../view/view_manager.cpp
    ../schematic/editor_controller.cpp
    ../schematic/tool_manager.cpp
    ../schematic/component_library.cpp
    ../schematic/symbol_property_panel.cpp
    ../schematic/interactions/line_draw_action.cpp
    ../schematic/interactions/circle_draw_action.cpp
    ../schematic/interactions/arc_draw_action.cpp
    ../schematic/interactions/polyline_draw_action.cpp
    ../schematic/interactions/spline_draw_action.cpp
    ../schematic/interactions/point_draw_action.cpp
    ../schematic/interactions/pin_place_action.cpp
    ../schematic/interactions/rect_draw_action.cpp
    ../schematic/interactions/select_action.cpp
    ../schematic/interactions/place_component_action.cpp
    ../schematic/interactions/wire_draw_action.cpp
    ../schematic/interactions/net_label_action.cpp
    ../schematic/interactions/text_draw_action.cpp
    ../schematic/interactions/port_place_action.cpp
    ../schematic/interactions/sheet_symbol_place_action.cpp
    ../schematic/interactions/bus_draw_action.cpp
    ../schematic/interactions/no_connect_action.cpp
)
target_include_directories(eda_view_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/schematic
    ${CMAKE_SOURCE_DIR}/view
    ${CMAKE_SOURCE_DIR}/dialogs
)
target_link_libraries(eda_view_tests PRIVATE
    eda_core
    GTest::gtest
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::OpenGLWidgets
    OpenGL::GL
)
gtest_discover_tests(eda_view_tests DISCOVERY_TIMEOUT 60
    PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

add_executable(common_tests
    actions_tests/actions_manager_test.cpp
    common/eda_json_settings_test.cpp
)
target_link_libraries(common_tests PRIVATE
    GTest::gtest
    SimpleEDA_headers
    common_lib
    spdlog::spdlog
    Qt${QT_VERSION_MAJOR}::Widgets
)
gtest_discover_tests(common_tests DISCOVERY_TIMEOUT 60
    PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

add_custom_command(TARGET common_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND}
        -Dsource="$<TARGET_FILE:common_lib>"
        -Ddest="$<TARGET_FILE_DIR:common_tests>"
        -P "${CMAKE_SOURCE_DIR}/cmake/copy_if_exists.cmake"
)

# 规模基线工具（P9 触发判断用）：不注册为测试，手动运行 eda_bench。
add_executable(eda_bench bench/bench_main.cpp)
target_link_libraries(eda_bench PRIVATE eda_core)
