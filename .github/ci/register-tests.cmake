# Discover installed test executables without depending on the original build directory
if(NOT IS_DIRECTORY "${TEST_DIRECTORY}")
    message(FATAL_ERROR "Set TEST_DIRECTORY to the extracted test directory")
endif()
get_filename_component(test_directory "${TEST_DIRECTORY}" ABSOLUTE)
file(GLOB test_executables LIST_DIRECTORIES false
    "${test_directory}/*_tests"
    "${test_directory}/*_tests.exe"
)
if(NOT test_executables)
    message(FATAL_ERROR "No test executables found in the artifact")
endif()

set(manifest "${test_directory}/CTestTestfile.cmake")
file(WRITE "${manifest}" "")
foreach(executable IN LISTS test_executables)
    get_filename_component(name "${executable}" NAME)
    string(REGEX REPLACE "_tests(\\.exe)?$" "" name "${name}")
    if(name STREQUAL "geometry")
        set(name "core.geometry")
    else()
        set(name "app.${name}")
    endif()
    file(APPEND "${manifest}"
        "add_test(\"${name}\" \"${executable}\")\n"
        "set_tests_properties(\"${name}\" PROPERTIES ENVIRONMENT \"QT_QPA_PLATFORM=offscreen\" TIMEOUT 30)\n"
    )
endforeach()
