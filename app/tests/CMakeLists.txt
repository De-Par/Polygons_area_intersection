find_package(Qt6 6.2 REQUIRED COMPONENTS Test)

function(add_polygons_ui_test target source test_name)
    add_executable(${target} ${source} ../resources/resources.qrc)
    set_target_properties(${target} PROPERTIES
        AUTOMOC ON AUTORCC ON INSTALL_RPATH_USE_LINK_PATH TRUE
    )
    target_link_libraries(${target} PRIVATE polygons_widgets Qt6::Test)
    target_compile_definitions(${target} PRIVATE
        POLYGONS_SAMPLE_FILE="${CMAKE_CURRENT_SOURCE_DIR}/../../sample.json")
    polygons_app_options(${target})

    add_test(NAME ${test_name} COMMAND ${target})
    set_tests_properties(${test_name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)
    install(TARGETS ${target}
        RUNTIME DESTINATION tests COMPONENT Tests EXCLUDE_FROM_ALL
    )
endfunction()

add_polygons_ui_test(ui_tests ui_tests.cpp app.ui)
add_polygons_ui_test(interaction_tests interaction_tests.cpp app.interaction)
add_polygons_ui_test(document_tests document_tests.cpp app.document)
add_polygons_ui_test(layout_tests layout_tests.cpp app.layout)
add_polygons_ui_test(workflow_tests workflow_tests.cpp app.workflow)
