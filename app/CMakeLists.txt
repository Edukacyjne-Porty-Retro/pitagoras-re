find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets PrintSupport)
# Sound is optional: without Qt Multimedia the program is silent (docs/media.md).
find_package(Qt6 6.5 QUIET COMPONENTS Multimedia)

# Qt 6.8's OpenGL wrapper still links Apple's AGL framework, which newer Xcode SDKs no longer have
# ("ld: framework 'AGL' not found"). The port uses no OpenGL of its own, so AGL is dropped.
if(APPLE AND TARGET WrapOpenGL::WrapOpenGL)
    get_target_property(pit_gl_libs WrapOpenGL::WrapOpenGL INTERFACE_LINK_LIBRARIES)
    if(pit_gl_libs)
        list(FILTER pit_gl_libs EXCLUDE REGEX "(^-framework AGL|/AGL\\.framework)$")
        set_target_properties(WrapOpenGL::WrapOpenGL PROPERTIES INTERFACE_LINK_LIBRARIES "${pit_gl_libs}")
    endif()
endif()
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
    datafolder.cpp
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

# The port's own icon (app/packaging; not the original's) for the Windows executable and the macOS
# bundle.
if(WIN32)
    target_sources(pitagoras PRIVATE packaging/pitagoras.rc)
elseif(APPLE)
    target_sources(pitagoras PRIVATE packaging/pitagoras.icns)
    set_source_files_properties(packaging/pitagoras.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(pitagoras PROPERTIES MACOSX_BUNDLE_ICON_FILE pitagoras.icns)
endif()

set_target_properties(pitagoras PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME "Pitagoras"
    MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.pitagoras-re"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)

# Installing (docs/packaging.md). The package holds the port only: the user points it at their own
# installed copy of the original on first run (docs/ui.md#the-data-folder).
install(TARGETS pitagoras
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# Wine's System font is LGPL-2.1-or-later: its licence, authors and source go with the binary.
set(PIT_LICENCE_FILES
    ${PROJECT_SOURCE_DIR}/third_party/wine-fonts/README.md
    ${PROJECT_SOURCE_DIR}/third_party/wine-fonts/COPYING.LIB
    ${PROJECT_SOURCE_DIR}/third_party/wine-fonts/AUTHORS
    ${PROJECT_SOURCE_DIR}/third_party/wine-fonts/system.sfd)
if(WIN32 OR APPLE)
    # windeployqt copies the Qt libraries and plugins beside the executable; macdeployqt into the
    # bundle. The README and the licences go beside it, at the top of the zip or the disk image.
    qt_generate_deploy_app_script(TARGET pitagoras OUTPUT_SCRIPT pit_deploy_script NO_UNSUPPORTED_PLATFORM_ERROR)
    install(SCRIPT ${pit_deploy_script})
    if(APPLE)
        # No Apple developer account (docs/packaging.md): an ad-hoc signature, which Apple silicon
        # needs to run the bundle at all once macdeployqt has changed its files.
        install(CODE [[
            execute_process(COMMAND codesign --force --deep --sign - "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/pitagoras.app"
                            COMMAND_ERROR_IS_FATAL ANY)
        ]])
    endif()
    install(FILES ${PROJECT_SOURCE_DIR}/README.md ${PROJECT_SOURCE_DIR}/LICENSE DESTINATION .)
    install(FILES ${PIT_LICENCE_FILES} DESTINATION licences/wine-fonts)
elseif(UNIX AND NOT APPLE)
    # Desktop entry and icon; the AppImage takes them from here (linuxdeploy bundles the Qt libraries).
    install(FILES packaging/pitagoras.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/pitagoras.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
    install(FILES ${PROJECT_SOURCE_DIR}/README.md ${PROJECT_SOURCE_DIR}/LICENSE DESTINATION ${CMAKE_INSTALL_DOCDIR})
    install(FILES ${PIT_LICENCE_FILES} DESTINATION ${CMAKE_INSTALL_DOCDIR}/wine-fonts)
endif()
