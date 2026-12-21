# Headless core: formats, markup, math layout, answer checking. No Qt, no UI.
configure_file(src/version.cpp.in ${CMAKE_CURRENT_BINARY_DIR}/version.cpp @ONLY)

add_library(pit_core STATIC
    ${CMAKE_CURRENT_BINARY_DIR}/version.cpp
)
target_include_directories(pit_core PUBLIC include)
