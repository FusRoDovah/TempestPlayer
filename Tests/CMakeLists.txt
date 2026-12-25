function(tempest_add_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES")
    qt_add_executable(${name} ${name}.cpp ${arg_SOURCES})
    target_link_libraries(${name} PRIVATE Qt6::Test ${arg_LIBRARIES})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        TIMEOUT 60
        ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1" # Otherwise CTest shows no output.
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
endfunction()

tempest_add_test(tst_entityid LIBRARIES tempest_core)
tempest_add_test(tst_logging LIBRARIES tempest_logging)
tempest_add_test(tst_settings LIBRARIES tempest_settings)
tempest_add_test(tst_database LIBRARIES tempest_database)
tempest_add_test(tst_mediafiles LIBRARIES tempest_media_io Qt6::Gui)
target_compile_definitions(tst_mediafiles PRIVATE TEMPEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Fixtures")
tempest_add_test(tst_library LIBRARIES tempest_application tempest_database)
tempest_add_test(tst_librarycontroller
    LIBRARIES tempest_application tempest_database tempest_media_io Qt6::Gui
)
target_compile_definitions(tst_librarycontroller PRIVATE TEMPEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Fixtures")
tempest_add_test(tst_extensioncontroller LIBRARIES tempest_application tempest_settings)
tempest_add_test(tst_avif LIBRARIES tempest_images)
target_compile_definitions(tst_avif PRIVATE TEMPEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Fixtures")
tempest_add_test(tst_lyrics
    SOURCES Support/FakePlaybackEngine.cpp Support/FakePlaybackEngine.h
    LIBRARIES tempest_application tempest_lyrics tempest_media_io tempest_settings TagLib::tag Qt6::Network
)
target_compile_definitions(tst_lyrics PRIVATE TEMPEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Fixtures")
tempest_add_test(tst_anime
    LIBRARIES tempest_application tempest_anime tempest_database tempest_settings Qt6::Network
)
tempest_add_test(tst_cast
    LIBRARIES tempest_application tempest_anime tempest_settings Qt6::Network
)
tempest_add_test(tst_animesync
    SOURCES Support/FakePlaybackEngine.cpp Support/FakePlaybackEngine.h
    LIBRARIES tempest_application tempest_anime tempest_database tempest_settings Qt6::Network
)
tempest_add_test(tst_videoname LIBRARIES tempest_core)
tempest_add_test(tst_playqueue LIBRARIES tempest_application)
tempest_add_test(tst_userdata
    SOURCES Support/FakePlaybackEngine.cpp Support/FakePlaybackEngine.h
    LIBRARIES tempest_application tempest_database tempest_settings
)
if(WIN32)
    tempest_add_test(tst_folderwatcher LIBRARIES tempest_filesystem)
endif()
tempest_add_test(tst_fakeengine
    SOURCES EngineContract.cpp Support/FakePlaybackEngine.cpp Support/FakePlaybackEngine.h
    LIBRARIES tempest_core
)
tempest_add_test(tst_mpvengine
    SOURCES EngineContract.cpp
    LIBRARIES tempest_backend_mpv
)
tempest_deploy_mpv(tst_mpvengine)
tempest_add_test(tst_audiooutput LIBRARIES tempest_backend_mpv)
tempest_deploy_mpv(tst_audiooutput)
target_compile_definitions(tst_audiooutput PRIVATE TEMPEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Fixtures")
tempest_add_test(tst_playbackcontroller
    SOURCES Support/FakePlaybackEngine.cpp Support/FakePlaybackEngine.h
    LIBRARIES tempest_application
)
tempest_add_test(tst_trackcontroller
    SOURCES Support/FakePlaybackEngine.cpp Support/FakePlaybackEngine.h
    LIBRARIES tempest_application tempest_settings
)
tempest_add_test(tst_videofile LIBRARIES tempest_backend_mpv Qt6::Gui)
tempest_deploy_mpv(tst_videofile)
target_compile_definitions(tst_videofile PRIVATE TEMPEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Fixtures")
tempest_add_test(tst_youtube LIBRARIES tempest_backend_youtube Qt6::Network)
tempest_add_test(tst_stream
    SOURCES Support/FakePlaybackEngine.cpp Support/FakePlaybackEngine.h
    LIBRARIES tempest_application tempest_backend_mpv tempest_settings Qt6::Network
)
tempest_deploy_mpv(tst_stream)
target_compile_definitions(tst_stream PRIVATE TEMPEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Fixtures")
tempest_add_test(tst_discord
    SOURCES Support/FakePlaybackEngine.cpp Support/FakePlaybackEngine.h
    LIBRARIES tempest_application tempest_covers tempest_discord tempest_settings Qt6::Network
)
target_compile_definitions(tst_discord PRIVATE TEMPEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Fixtures")
tempest_add_test(tst_audiocontroller
    SOURCES Support/FakePlaybackEngine.cpp Support/FakePlaybackEngine.h
    LIBRARIES tempest_application tempest_settings
)
tempest_add_test(tst_subtitlestyle
    SOURCES Support/FakePlaybackEngine.cpp Support/FakePlaybackEngine.h
    LIBRARIES tempest_application tempest_settings
)
tempest_add_test(tst_mediacontrols
    SOURCES Support/FakePlaybackEngine.cpp Support/FakePlaybackEngine.h
    LIBRARIES tempest_application tempest_settings
)
tempest_add_test(tst_shell
    SOURCES Support/FakePlaybackEngine.cpp Support/FakePlaybackEngine.h
    LIBRARIES tempest_presentation tempest_presentationplugin tempest_settings tempest_database tempest_media_io tempest_watch tempest_themes
)
target_include_directories(tst_shell PRIVATE "${PROJECT_SOURCE_DIR}/App") # MotifImageProvider.h, as main.cpp uses it
target_compile_definitions(tst_shell PRIVATE TEMPEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/Fixtures" TEMPEST_THEMES_DIR="${TEMPEST_THEMES_DIR}")
set_property(TEST tst_shell APPEND PROPERTY ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_FONTDIR=$ENV{SystemRoot}/Fonts")
if(WIN32)
    tempest_add_test(tst_secrets LIBRARIES tempest_platform_win)
    tempest_add_test(tst_extensions LIBRARIES tempest_application tempest_extensions tempest_settings Qt6::Network)
    tempest_add_test(tst_stremioaddons LIBRARIES tempest_application tempest_extensions tempest_settings Qt6::Network)
endif()

# Configures a tiny project that breaks the layer rules and expects the check
# to name the offending link.
add_test(NAME tst_layercheck
    COMMAND ${CMAKE_COMMAND}
        -S "${CMAKE_CURRENT_SOURCE_DIR}/LayerCheck"
        -B "${CMAKE_CURRENT_BINARY_DIR}/LayerCheck"
)
set_tests_properties(tst_layercheck PROPERTIES
    PASS_REGULAR_EXPRESSION "Layer violation: tempest_core must not link tempest_database"
)
if(TEMPEST_WITH_SPOTIFY)
    tempest_add_test(tst_spotify LIBRARIES tempest_spotify Qt6::Network)
endif()
tempest_add_test(tst_themes
    LIBRARIES tempest_application tempest_themes tempest_settings
)
target_compile_definitions(tst_themes PRIVATE TEMPEST_THEMES_DIR="${TEMPEST_THEMES_DIR}")
tempest_add_test(tst_motif
    LIBRARIES tempest_application tempest_themes tempest_settings Qt6::Gui
)
target_compile_definitions(tst_motif PRIVATE TEMPEST_THEMES_DIR="${TEMPEST_THEMES_DIR}")
tempest_add_test(tst_homeshare
    LIBRARIES tempest_application tempest_settings
)
tempest_add_test(tst_watchsync
    LIBRARIES tempest_application tempest_watch tempest_database tempest_settings
)
