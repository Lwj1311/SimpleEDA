add_library(eda_core SHARED
    geometry.cpp
    symbol_registry.cpp
    symbol_library.cpp
    document.cpp
    document_check.cpp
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
    io/symbol_library_json.cpp
    io/schematic_json.cpp
    io/project_json.cpp
)

add_library(SimpleEDA::core ALIAS eda_core)

# Windows 下没有逐类导出宏，交给 CMake 从目标文件自动生成 .def；
# 这样公共 API 可以直接被主程序/测试通过导入库链接，不必给每个类加
# __declspec(dllexport)。非 Windows 平台该属性无副作用。
set_target_properties(eda_core PROPERTIES
    WINDOWS_EXPORT_ALL_SYMBOLS ON
)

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
