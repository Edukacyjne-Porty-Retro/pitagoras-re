# Headless core: formats, markup, math layout, answer checking. No Qt, no UI.
configure_file(src/version.cpp.in ${CMAKE_CURRENT_BINARY_DIR}/version.cpp @ONLY)

add_library(pit_core STATIC
    ${CMAKE_CURRENT_BINARY_DIR}/version.cpp
    src/answer.cpp
    src/answerfield.cpp
    src/archive.cpp
    src/bmp.cpp
    src/bytes.cpp
    src/catalog.cpp
    src/cp1250.cpp
    src/dump.cpp
    src/evaluate.cpp
    src/markup.cpp
    src/ne.cpp
    src/mathlayout.cpp
    src/picture.cpp
    src/results.cpp
    src/tests.cpp
    src/help.cpp
    src/riff.cpp
    src/scoring.cpp
    src/strings.cpp
)
target_include_directories(pit_core PUBLIC include PRIVATE src)
