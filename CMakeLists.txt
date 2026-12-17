cmake_minimum_required(VERSION 3.28)

# set the project name and languages
project(Mole LANGUAGES CXX)

# set the C++ standard to C++20
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

if (MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    # Strictly Microsoft cl.exe
    add_compile_options(/MP)
    add_compile_options("$<$<CONFIG:Debug>:/Zf>")
    add_link_options("$<$<CONFIG:Debug>:/DEBUG:FASTLINK>")
else()
    # Clang, GCC, or clang-cl
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_DEBUG OFF)
endif()

# external library flags
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_GLSL ON CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_MSL ON CACHE BOOL "" FORCE)
set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
set(ENABLE_GLSLANG_BINARIES OFF CACHE BOOL "" FORCE)
set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
set(REPROC++ ON CACHE BOOL "" FORCE)
set(REPROC_TESTS OFF CACHE BOOL "" FORCE)
set(REPROC_EXAMPLES OFF CACHE BOOL "" FORCE)

# external subdirectories
add_subdirectory(external/glfw)
add_subdirectory(external/glm)
add_subdirectory(external/spirv-cross)
add_subdirectory(external/glslang)
add_subdirectory(external/doctest)
add_subdirectory(external/vma-hpp)
add_subdirectory(external/reproc)

# Applied to Mole's own targets only: a switch over an enum without `default:` must handle every enumerator.
set(MOLE_COMPILE_OPTIONS $<$<CXX_COMPILER_ID:Clang,GNU>:-Werror=switch>)

# project subdirectories
add_subdirectory(src/core)

add_subdirectory(src/editor)
add_subdirectory(tests/)