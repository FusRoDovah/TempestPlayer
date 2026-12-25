cmake_minimum_required(VERSION 3.25)

project(TempestPlayer VERSION 0.14.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The app for Android has its own interface and needs only some of the parts.
if(ANDROID)
    include(Mobile/Android.cmake)
    return()
endif()

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Network Qml Quick Svg Test WebView)
find_package(unofficial-sqlite3 CONFIG REQUIRED)
find_package(taglib CONFIG REQUIRED)
find_package(qjs CONFIG REQUIRED)
find_package(lexbor CONFIG REQUIRED)
find_package(libavif CONFIG REQUIRED)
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

# The Tempest themes that every Tempest app shares, at a fixed version (github.com/FusRoDovah/TempestThemes).
# Only data: themes as JSON with their background art, and the fonts they name.
include(FetchContent)
FetchContent_Declare(tempest_themes_data
    URL https://github.com/FusRoDovah/TempestThemes/archive/refs/tags/v0.2.3.zip
    URL_HASH SHA256=8d077f45cbc6a7ff1a921ac70357f5d6f2429db2546cf329a319d97635553e66
    SOURCE_SUBDIR no-cmake-here
)
FetchContent_MakeAvailable(tempest_themes_data)
set(TEMPEST_THEMES_DIR "${tempest_themes_data_SOURCE_DIR}")
file(GLOB_RECURSE TEMPEST_THEME_FILES
    "${TEMPEST_THEMES_DIR}/themes/*/theme.json" "${TEMPEST_THEMES_DIR}/themes/*/motif.svg"
    "${TEMPEST_THEMES_DIR}/fonts/fonts.json" "${TEMPEST_THEMES_DIR}/fonts/*.ttf" "${TEMPEST_THEMES_DIR}/fonts/*.txt")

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
