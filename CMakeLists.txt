cmake_minimum_required(VERSION 3.25)

project(TempestPlayer VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Qml Quick Test)
find_package(unofficial-sqlite3 CONFIG REQUIRED)
qt_standard_project_setup(REQUIRES 6.12)

if(MSVC)
    add_compile_options(/W4 /utf-8)
endif()

include(cmake/Layers.cmake)
include(CTest)

add_subdirectory(third_party/mpv)
add_subdirectory(Core)
add_subdirectory(Infrastructure)
add_subdirectory(Backends/Mpv)
add_subdirectory(App)
add_subdirectory(Prototypes/Video)
if(BUILD_TESTING)
    add_subdirectory(Tests)
endif()

tempest_check_layers()
