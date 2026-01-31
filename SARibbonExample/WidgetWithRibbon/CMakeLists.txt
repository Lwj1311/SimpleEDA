cmake_minimum_required(VERSION 3.18)
SET(VERSION_SHORT 0.1)
project(WidgetWithRibbon VERSION ${VERSION_SHORT})
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# 显示定义FRAMELESSHELPER_FEATURE_static_build为-1 否则库引用会失败
add_definitions(-DFRAMELESSHELPER_FEATURE_static_build=-1)
# qt库加载，最低要求5.9
find_package(QT NAMES Qt6 Qt5 COMPONENTS Core REQUIRED)
find_package(Qt${QT_VERSION_MAJOR} 5.9 COMPONENTS Core Gui Widgets REQUIRED)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

include_directories(${CMAKE_SOURCE_DIR}/3rdlib/include/SARibbonBar)

add_library(SARibbonBar_Lib UNKNOWN IMPORTED)
set_target_properties(SARibbonBar_Lib PROPERTIES
    IMPORTED_LOCATION "${CMAKE_SOURCE_DIR}/3rdlib/lib/Debug/SARibbonBard.lib"
)

add_executable(WidgetWithRibbon
    RibbonWidget.h
    RibbonWidget.cpp
    MainWidget.h
    MainWidget.cpp
    MainWidget.ui
    InnerWidget.h
    InnerWidget.cpp
    InnerWidget.ui
    main.cpp
    icon.qrc
)
if(WIN32)
    set_target_properties(WidgetWithRibbon PROPERTIES WIN32_EXECUTABLE TRUE)
endif()


# target_link_libraries(WidgetWithRibbon PUBLIC SARibbonBar::SARibbonBar)
target_link_libraries(WidgetWithRibbon PRIVATE
    SARibbonBar_Lib
    # 如果还需要 Qt 的库，也在这里添加
)

target_link_libraries(WidgetWithRibbon PUBLIC
                                       Qt${QT_VERSION_MAJOR}::Core 
                                       Qt${QT_VERSION_MAJOR}::Gui 
                                       Qt${QT_VERSION_MAJOR}::Widgets
)


# 定义 DLL 的路径
set(SARIBBON_DLL_PATH "${CMAKE_SOURCE_DIR}/3rdlib/bin/SARibbonBard.dll")

# 在编译完成后执行复制命令
add_custom_command(TARGET WidgetWithRibbon POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${SARIBBON_DLL_PATH}"
    "$<TARGET_FILE_DIR:WidgetWithRibbon>"
)

# include(GNUInstallDirs)

# set_target_properties(WidgetWithRibbon PROPERTIES
#     AUTOMOC ON
#     AUTORCC ON
#     AUTOUIC ON
#     CXX_EXTENSIONS OFF
#     DEBUG_POSTFIX ${CMAKE_DEBUG_POSTFIX}
#     VERSION ${SARIBBON_VERSION}
#     EXPORT_NAME WidgetWithRibbon
#     ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR}"
#     LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR}"
#     RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}"
# )

# install(TARGETS WidgetWithRibbon
#     RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
#     LIBRARY DESTINATION ${CMAKE_INSTALL_BINDIR}
#     ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
# )