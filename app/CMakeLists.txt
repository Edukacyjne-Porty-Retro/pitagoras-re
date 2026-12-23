find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets PrintSupport)
# Sound is optional: without Qt Multimedia the program is silent (docs/media.md).
find_package(Qt6 6.5 QUIET COMPONENTS Multimedia)
qt_standard_project_setup()

qt_add_executable(pitagoras WIN32 MACOSX_BUNDLE
    avi.cpp
    avi.hpp
    chooserdialog.cpp
    chooserdialog.hpp
    exeresources.cpp
    exeresources.hpp
    exercisewindow.cpp
    exercisewindow.hpp
    main.cpp
    mainwindow.cpp
    mainwindow.hpp
    resultswindows.cpp
    resultswindows.hpp
    session.cpp
    session.hpp
    studentstore.cpp
    studentstore.hpp
    systemtools.cpp
    systemtools.hpp
    textbookwindow.cpp
    textbookwindow.hpp
    studentdialog.cpp
    systemfont.cpp
    systemfont.hpp
    studentdialog.hpp
    topicswindow.cpp
    topicswindow.hpp
    widgets.cpp
    widgets.hpp
    zakresdialog.cpp
    zakresdialog.hpp
    pagelayout.cpp
    pagelayout.hpp
    pagepainter.cpp
    pagepainter.hpp
    aboutdialog.cpp
    helpwindow.cpp
    pomocnik.cpp
    printresults.cpp
    pomocnik.hpp
    sounds.cpp
    sounds.hpp
)
# Wine's System font for code page 1250 (LGPL-2.1-or-later; source and licence beside it).
qt_add_resources(pitagoras fonts
    PREFIX /fonts
    BASE ${PROJECT_SOURCE_DIR}/third_party/wine-fonts
    FILES ${PROJECT_SOURCE_DIR}/third_party/wine-fonts/vgasyse.fon
)
target_link_libraries(pitagoras PRIVATE pit_core Qt6::Core Qt6::Gui Qt6::Widgets Qt6::PrintSupport)
if(TARGET Qt6::Multimedia)
    target_link_libraries(pitagoras PRIVATE Qt6::Multimedia)
    target_compile_definitions(pitagoras PRIVATE PIT_HAVE_MULTIMEDIA)
endif()

set_target_properties(pitagoras PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME "Pitagoras"
    MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.pitagoras-re"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)
