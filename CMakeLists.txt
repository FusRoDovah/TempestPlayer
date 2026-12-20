cmake_minimum_required(VERSION 3.25)

project(TempestPlayer VERSION 0.4.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Network Qml Quick Test WebView)
find_package(unofficial-sqlite3 CONFIG REQUIRED)
find_package(taglib CONFIG REQUIRED)
find_package(qjs CONFIG REQUIRED)
find_package(lexbor CONFIG REQUIRED)
qt_standard_project_setup(REQUIRES 6.12)

if(MSVC)
    add_compile_options(/W4 /utf-8)
endif()

# One root for all QML modules, so tools can resolve imports between them.
set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml")

# Spotify's rules do not allow a player that also plays other services. It is
# included all the same, by decision of the owner; this switch takes it out.
option(TEMPEST_WITH_SPOTIFY "Build the Spotify integration" ON)

include(cmake/Layers.cmake)
include(CTest)

add_subdirectory(third_party/mpv)
add_subdirectory(Core)
add_subdirectory(Application)
add_subdirectory(Infrastructure)
add_subdirectory(Backends/Mpv)
add_subdirectory(Backends/YouTube)
add_subdirectory(Presentation)
add_subdirectory(App)
add_subdirectory(Prototypes/Video)
if(BUILD_TESTING)
    add_subdirectory(Tests)
endif()

tempest_check_layers()
