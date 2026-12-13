add_library(eda_core STATIC
    geometry.cpp
    document.cpp
    scene.cpp
    selection.cpp
    commands.cpp
    connectivity.cpp
    bom.cpp
    erc.cpp
    drc.cpp
    project.cpp
    hierarchy.cpp
    hierarchical_netlist.cpp
    hierarchical_bom.cpp
    hierarchical_erc.cpp
    annotation.cpp
    io/json_fields.cpp
    io/component_library_json.cpp
    io/schematic_json.cpp
    io/project_json.cpp
)

add_library(SimpleEDA::core ALIAS eda_core)

target_compile_features(eda_core PUBLIC cxx_std_20)
target_include_directories(eda_core
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>"
)
target_link_libraries(eda_core
    PUBLIC
        Eigen3::Eigen
        nlohmann_json::nlohmann_json
)
