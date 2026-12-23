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

# On Windows the executable and the Qt DLLs go to the package's top folder.
if(WIN32)
    set(CMAKE_INSTALL_BINDIR "." CACHE STRING "Executables")
endif()
include(GNUInstallDirs)

if(PIT_BUILD_APP)
    add_subdirectory(app)
    # `cpack` makes the Windows zip and the macOS disk image (docs/packaging.md); the Linux AppImage
    # is built by linuxdeploy.
    set(CPACK_PACKAGE_NAME "pitagoras")
    set(CPACK_PACKAGE_VENDOR "pitagoras-re")
    if(APPLE)
        set(CPACK_GENERATOR "DragNDrop")
    else()
        set(CPACK_GENERATOR "ZIP")
    endif()
    set(CPACK_PACKAGE_FILE_NAME "pitagoras-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
    set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)
    set(CPACK_DMG_VOLUME_NAME "Pitagoras")
    include(CPack)
endif()

if(PIT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
