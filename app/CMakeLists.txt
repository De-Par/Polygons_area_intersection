cmake_minimum_required(VERSION 3.21)

project(PolygonsApp VERSION 1.0.0 DESCRIPTION "Qt desktop frontend for PolygonsCore" LANGUAGES CXX)

# The workspace supplies the target; a standalone app uses the installed package
if(NOT TARGET Polygons::Core)
    find_package(PolygonsCore 1.0 CONFIG REQUIRED)
endif()
find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)
include(cmake/compiler_options.cmake)

add_library(polygons_widgets STATIC
    src/io/polygon_document.cpp
    src/io/polygon_document.hpp
    src/ui/editor_limits.hpp
    src/ui/main_window.cpp
    src/ui/main_window.hpp
    src/ui/polygon_canvas.cpp
    src/ui/polygon_canvas.hpp
    src/ui/polygon_dialog.cpp
    src/ui/polygon_dialog.hpp
    src/ui/polygon_item_delegate.cpp
    src/ui/polygon_item_delegate.hpp
    src/ui/polygon_list_model.cpp
    src/ui/polygon_list_model.hpp
    src/ui/polygon_list_view.cpp
    src/ui/polygon_list_view.hpp
    src/ui/theme.hpp
)
set_target_properties(polygons_widgets PROPERTIES AUTOMOC ON)
target_include_directories(polygons_widgets PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(polygons_widgets PUBLIC Polygons::Core Qt6::Widgets)
polygons_app_options(polygons_widgets)

qt_add_executable(Polygons src/main.cpp resources/resources.qrc)
target_compile_definitions(Polygons PRIVATE POLYGONS_APP_VERSION="${PROJECT_VERSION}")
target_link_libraries(Polygons PRIVATE polygons_widgets)
polygons_app_options(Polygons)
include(cmake/deployment.cmake)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
