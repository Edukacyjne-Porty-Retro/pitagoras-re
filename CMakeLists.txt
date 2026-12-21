cmake_minimum_required(VERSION 3.21)

project(pitagoras
    VERSION 0.0.1
    DESCRIPTION "Port of Pitagoras 2000 (Nahlik Soft) to Windows, Linux and macOS"
    LANGUAGES CXX)

# The core, the CLI and the tests need no Qt; only the app does.
option(PIT_BUILD_APP "Build the Qt 6 application" ON)
option(PIT_BUILD_TESTS "Build the tests" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wshadow)
endif()

add_subdirectory(core)
add_subdirectory(cli)

if(PIT_BUILD_APP)
    add_subdirectory(app)
endif()

if(PIT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
