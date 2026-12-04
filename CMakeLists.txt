cmake_minimum_required(VERSION 3.21)

project(Polygons VERSION 1.0.0 DESCRIPTION "Polygon geometry core and Qt desktop app" LANGUAGES CXX)

option(POLYGONS_BUILD_GUI "Build the Qt desktop application" ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(CTest)
add_subdirectory(core)
if(POLYGONS_BUILD_GUI)
    add_subdirectory(app)
endif()
