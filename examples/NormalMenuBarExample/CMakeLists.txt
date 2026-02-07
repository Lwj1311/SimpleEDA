cmake_minimum_required(VERSION 3.10)
SET(VERSION_SHORT 0.1)
project(NormalMenuBarExample VERSION ${VERSION_SHORT})
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# qt库加载，最低要求5.9
find_package(QT NAMES Qt6 Qt5 COMPONENTS Core REQUIRED)
find_package(Qt${QT_VERSION_MAJOR} 5.9 COMPONENTS Core Gui Widgets REQUIRED)


## Use top-level imported SARibbonBarLib target


add_executable(NormalMenuBarExample
    MainWindow.h
    MainWindow.cpp
    MainWindow.ui
    main.cpp
)
if(WIN32)
    set_target_properties(NormalMenuBarExample PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

target_include_directories(NormalMenuBarExample PRIVATE ${CMAKE_SOURCE_DIR}/3rdlib/include/SARibbonBar)
target_link_libraries(NormalMenuBarExample PUBLIC
                                       Qt${QT_VERSION_MAJOR}::Core 
                                       Qt${QT_VERSION_MAJOR}::Gui 
                                       Qt${QT_VERSION_MAJOR}::Widgets
                                       SARibbonBarLib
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
    "$<TARGET_FILE:SARibbonBarLib>"
    "$<TARGET_FILE_DIR:NormalMenuBarExample>"
    COMMENT "Copying SARibbonBard.dll to output directory..."
)