set_target_properties(Polygons PROPERTIES
    AUTORCC ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.de-par.polygons"
    MACOSX_BUNDLE_BUNDLE_NAME "Polygons"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS Polygons BUNDLE DESTINATION . RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

option(POLYGONS_DEPLOY_QT "Bundle Qt runtime dependencies when installing the app" OFF)
if(POLYGONS_DEPLOY_QT)
    if(Qt6_VERSION VERSION_LESS 6.5)
        message(FATAL_ERROR "Qt runtime deployment requires Qt 6.5 or later")
    endif()
    if(APPLE)
        set_target_properties(Polygons PROPERTIES
            INSTALL_RPATH "@executable_path/../Frameworks"
        )
    elseif(UNIX)
        qt_import_plugins(Polygons INCLUDE Qt6::QOffscreenIntegrationPlugin)
        set_target_properties(Polygons PROPERTIES
            INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}"
        )
    endif()
    qt_generate_deploy_app_script(TARGET Polygons OUTPUT_SCRIPT deploy_script NO_TRANSLATIONS)
    install(SCRIPT "${deploy_script}")
endif()
