cmake_minimum_required(VERSION 3.5)

SET(VERSION_SHORT 0.1)
project(eigen_example VERSION ${VERSION_SHORT})

# find_package(Eigen3 REQUIRED)

add_executable( eigen_example
                test.cpp
                )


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

set_target_properties(eigen_example PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${OUTPUT_LIB_DIR}"
    RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_BIN_DIR}"
)

target_link_libraries( eigen_example PRIVATE
                       SimpleEDA_headers
                        # Eigen3::Eigen
                       )