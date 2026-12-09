# Copyright (c) Microsoft Corporation.
# Licensed under the MIT license.
cmake_minimum_required(VERSION 3.13)
project(d3d9on12)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(ShaderConverter)
add_subdirectory(src)

if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(D3D9ON12_IS_TOP_LEVEL ON)
else()
    set(D3D9ON12_IS_TOP_LEVEL OFF)
endif()
option(D3D9ON12_BUILD_TESTS "Build the D3D9On12 tests" ${D3D9ON12_IS_TOP_LEVEL})
if (D3D9ON12_BUILD_TESTS)
    add_subdirectory(tests)
endif()
