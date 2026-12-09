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
