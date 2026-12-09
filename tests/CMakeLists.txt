# Copyright (c) Microsoft Corporation.
# Licensed under the MIT license.
include(FetchContent)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        063de7e9578f82b369302001269680b4b1553359 # v1.18.0
)
FetchContent_MakeAvailable(googletest)

file(GLOB SRC CONFIGURE_DEPENDS *.cpp)
file(GLOB INC *.h)

add_executable(d3d9on12test ${SRC} ${INC})
target_link_libraries(d3d9on12test gtest d3d9 d3d12 gdi32 user32)
if (MSVC)
    target_compile_options(d3d9on12test PRIVATE /W4 /WX)
endif()

# The tests load the d3d9on12.dll next to them unless --d3d9on12=<path> is given.
add_dependencies(d3d9on12test d3d9on12)
add_custom_command(TARGET d3d9on12test POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:d3d9on12> $<TARGET_FILE_DIR:d3d9on12test>)

# The tests run on the D3D12 Agility SDK, and with --warp on the WARP
# redistributable, from the NuGet packages in packages.config.
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/packages.config ${CMAKE_CURRENT_BINARY_DIR}/packages.config COPYONLY)
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/packages.config PACKAGES_CONFIG)
string(REGEX MATCH "\"Microsoft.Direct3D.D3D12\" version=\"1\\.([0-9]+)\\.[0-9]+\"" _ ${PACKAGES_CONFIG})
set(D3D12_SDK_VERSION ${CMAKE_MATCH_1})
string(REGEX MATCH "\"Microsoft.Direct3D.D3D12\" version=\"([0-9.]+)\"" _ ${PACKAGES_CONFIG})
set(D3D12_PACKAGE ${CMAKE_BINARY_DIR}/packages/Microsoft.Direct3D.D3D12.${CMAKE_MATCH_1}/build/native/bin)
string(REGEX MATCH "\"Microsoft.Direct3D.WARP\" version=\"([0-9.]+)\"" _ ${PACKAGES_CONFIG})
set(WARP_PACKAGE ${CMAKE_BINARY_DIR}/packages/Microsoft.Direct3D.WARP.${CMAKE_MATCH_1}/build/native/bin)

string(TOLOWER ${CMAKE_CXX_COMPILER_ARCHITECTURE_ID} PACKAGE_ARCH)
if (PACKAGE_ARCH STREQUAL "x86")
    set(PACKAGE_ARCH win32)
endif()

target_compile_definitions(d3d9on12test PRIVATE D3D12_AGILITY_SDK_VERSION=${D3D12_SDK_VERSION})
add_custom_command(TARGET d3d9on12test POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:d3d9on12test>/D3D12 $<TARGET_FILE_DIR:d3d9on12test>/WARP
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${D3D12_PACKAGE}/${PACKAGE_ARCH}/D3D12Core.dll ${D3D12_PACKAGE}/${PACKAGE_ARCH}/d3d12SDKLayers.dll $<TARGET_FILE_DIR:d3d9on12test>/D3D12
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${WARP_PACKAGE}/${PACKAGE_ARCH}/d3d10warp.dll $<TARGET_FILE_DIR:d3d9on12test>/WARP)
