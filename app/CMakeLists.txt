find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets)
qt_standard_project_setup()

qt_add_executable(pitagoras WIN32 MACOSX_BUNDLE
    main.cpp
    pagepainter.cpp
    pagepainter.hpp
)
target_link_libraries(pitagoras PRIVATE pit_core Qt6::Core Qt6::Gui Qt6::Widgets)

set_target_properties(pitagoras PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME "Pitagoras"
    MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.pitagoras-re"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)
