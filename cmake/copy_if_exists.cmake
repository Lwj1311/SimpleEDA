# /*
#  * copy_if_exists.cmake
#  *
#  * Author: Liu Weijian
#  * Date: 2026-02-07
#  * Email: lweijian210@gmail.com
#  *
#  * Description: CMake helper script to safely copy files with existence checking.
#  *              Verifies source file exists before copying to destination directory.
#  *              Used by post-build commands to ensure required DLLs are deployed.
#  *
#  * Last Modified: 2026-02-07
#  * Last Modified By: Liu Weijian
#  *
#  * Copyright (c) 2026 SimpleEDA. All rights reserved.
#  */

# copy_if_exists.cmake
# Usage: cmake -Dsource="/path/to/src.dll" -Ddest="/path/to/dest/dir" -P copy_if_exists.cmake
if(NOT DEFINED source)
    message(FATAL_ERROR "copy_if_exists: variable 'source' not provided")
endif()
if(NOT DEFINED dest)
    message(FATAL_ERROR "copy_if_exists: variable 'dest' not provided")
endif()

if(NOT EXISTS "${source}")
    message(FATAL_ERROR "copy_if_exists: source file does not exist: ${source}")
else()
    message(STATUS "copy_if_exists: copying ${source} -> ${dest}")
    file(COPY "${source}" DESTINATION "${dest}")
endif()
