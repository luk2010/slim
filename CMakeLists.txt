cmake_minimum_required(VERSION 3.20)
project(Slim VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Build options
option(SLIM_BUILD_TESTS "Build Slim unit tests" ON)
option(SLIM_BUILD_BACKENDS "Build all backend modules" ON)
option(SLIM_BUILD_CLI "Build the Slim CLI driver" ON)

# Output directories
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Core library
add_subdirectory(src/core)

# Plugin system
add_subdirectory(src/plugin)

# VM (interpreter + JIT)
add_subdirectory(src/vm)

# Backend modules
if(SLIM_BUILD_BACKENDS)
    add_subdirectory(src/backends/glsl)
    add_subdirectory(src/backends/spirv)
    add_subdirectory(src/backends/msl)
    add_subdirectory(src/backends/hlsl)
    add_subdirectory(src/backends/cpp)
endif()

# CLI driver
if(SLIM_BUILD_CLI)
    add_subdirectory(src/cli)
endif()

# Tests
if(SLIM_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
