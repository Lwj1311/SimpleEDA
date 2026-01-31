cmake_minimum_required(VERSION 3.10)
SET(VERSION_SHORT 0.1)
project(NormalMenuBarExample VERSION ${VERSION_SHORT})
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# qt库加载，最低要求5.9
find_package(QT NAMES Qt6 Qt5 COMPONENTS Core REQUIRED)
find_package(Qt${QT_VERSION_MAJOR} 5.9 COMPONENTS Core Gui Widgets REQUIRED)


add_library(SARibbonBar_Lib UNKNOWN IMPORTED)
set_target_properties(SARibbonBar_Lib PROPERTIES
    IMPORTED_LOCATION "${CMAKE_SOURCE_DIR}/3rdlib/lib/Debug/SARibbonBard.lib"
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/3rdlib/include/SARibbonBar"

    BIN_DLL_LOCATION "${CMAKE_SOURCE_DIR}/3rdlib/bin/SARibbonBard.dll"
)


add_executable(NormalMenuBarExample
    MainWindow.h
    MainWindow.cpp
    MainWindow.ui
    main.cpp
)
if(WIN32)
    set_target_properties(NormalMenuBarExample PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

target_link_libraries(NormalMenuBarExample PUBLIC
                                       Qt${QT_VERSION_MAJOR}::Core 
                                       Qt${QT_VERSION_MAJOR}::Gui 
                                       Qt${QT_VERSION_MAJOR}::Widgets
                                       SARibbonBar_Lib
                                       )

set_target_properties(NormalMenuBarExample PROPERTIES
    AUTOMOC ON
    AUTORCC ON
    AUTOUIC ON
    CXX_EXTENSIONS OFF
    DEBUG_POSTFIX ${CMAKE_DEBUG_POSTFIX}
    EXPORT_NAME NormalMenuBarExample
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

add_custom_command(TARGET NormalMenuBarExample POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    # "${SARIBBON_DLL_PATH}"
    "$<TARGET_PROPERTY:SARibbonBar_Lib,BIN_DLL_LOCATION>"
    "$<TARGET_FILE_DIR:NormalMenuBarExample>"
    COMMENT "Copying SARibbonBard.dll to output directory..."
)