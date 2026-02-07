cmake_minimum_required(VERSION 3.10)
SET(VERSION_SHORT 0.1)
project(UseNativeFrameExample VERSION ${VERSION_SHORT})

set(CMAKE_INCLUDE_CURRENT_DIR ON)
# set(CMAKE_AUTOMOC ON)
# set(CMAKE_AUTORCC ON)
# set(CMAKE_AUTOUIC ON)
# qt库加载，最低要求5.8
find_package(QT NAMES Qt6 Qt5 COMPONENTS Core REQUIRED)
find_package(Qt${QT_VERSION_MAJOR} 5.8 COMPONENTS Core Gui Widgets REQUIRED)

## Use top-level imported SARibbonBarLib target



add_executable(UseNativeFrameExample
    mainwindow.h
    mainwindow.cpp
    main.cpp
    resouce.qrc
)
if(WIN32)
    set_target_properties(UseNativeFrameExample PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
endif()
# if(NOT TARGET SARibbonBar)
#     # 说明这个例子是单独加载
#     message(STATUS "NOT TARGET SARibbonBar find_package(SARibbonBar REQUIRED)")
#     find_package(SARibbonBar REQUIRED)
# endif()
# target_link_libraries(UseNativeFrameExample PUBLIC SARibbonBar::SARibbonBar)

target_include_directories(UseNativeFrameExample PRIVATE ${CMAKE_SOURCE_DIR}/3rdlib/include/SARibbonBar)
target_link_libraries(UseNativeFrameExample PUBLIC
                                       Qt${QT_VERSION_MAJOR}::Core 
                                       Qt${QT_VERSION_MAJOR}::Gui 
                                       Qt${QT_VERSION_MAJOR}::Widgets
                                       SARibbonBarLib
                                       )
                                           
message(STATUS "CMAKE_DEBUG_POSTFIX : ${CMAKE_DEBUG_POSTFIX}")
message(STATUS "CMAKE_BINARY_DIR : ${CMAKE_BINARY_DIR}")

# Set output directories based on Debug/Release
if(CMAKE_CONFIGURATION_TYPES)
    # Multi-config generator (Visual Studio)
    set(OUTPUT_BIN_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>/bin")
    set(OUTPUT_LIB_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>/lib")
else()
    # Single-config generator (Ninja, Unix Makefiles)
    set(OUTPUT_BIN_DIR "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}/bin")
    set(OUTPUT_LIB_DIR "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}/lib")
endif()

set_target_properties(UseNativeFrameExample PROPERTIES
    AUTOMOC ON
    AUTORCC ON
    AUTOUIC ON
    CXX_EXTENSIONS OFF
    DEBUG_POSTFIX ${CMAKE_DEBUG_POSTFIX}
    EXPORT_NAME UseNativeFrameExample
    ARCHIVE_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
    RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_BIN_DIR}"
)

# install(TARGETS UseNativeFrameExample
#     RUNTIME DESTINATION bin
#     LIBRARY DESTINATION bin
#     ARCHIVE DESTINATION lib
# )
# set(SARIBBON_DLL_PATH "${CMAKE_SOURCE_DIR}/3rdlib/bin/SARibbonBard.dll")
# 在编译完成后执行复制命令
add_custom_command(TARGET UseNativeFrameExample POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    # "${SARIBBON_DLL_PATH}"
    "$<TARGET_FILE:SARibbonBarLib>"
    "$<TARGET_FILE_DIR:UseNativeFrameExample>"
    COMMENT "Copying SARibbonBard.dll to output directory..."
)