qt_add_executable(tempest_player main.cpp MotifImageProvider.h)
if(WIN32)
    enable_language(RC)
    target_sources(tempest_player PRIVATE Icon/TempestPlayer.rc)
endif()

set(TEMPEST_APP_QML Main.qml YouTubeView.qml)
if(TEMPEST_WITH_SPOTIFY)
    list(APPEND TEMPEST_APP_QML SpotifyPage.qml SpotifyStats.qml)
endif()
qt_add_qml_module(tempest_player
    URI Tempest.App
    QML_FILES ${TEMPEST_APP_QML}
)

qt_add_resources(tempest_player tempest_theme_files
    PREFIX "/tempest"
    BASE "${TEMPEST_THEMES_DIR}"
    FILES ${TEMPEST_THEME_FILES}
)

set_target_properties(tempest_player PROPERTIES
    OUTPUT_NAME TempestPlayer
    WIN32_EXECUTABLE ON
)

# Public; it only names the application to Discord.
set(TEMPEST_DISCORD_APPLICATION_ID "1582917569340506174" CACHE STRING "Discord application for Rich Presence")
# Public as well. Without one, users have to create an app at AniList to sync.
set(TEMPEST_ANILIST_CLIENT_ID "60868" CACHE STRING "AniList application for syncing watch lists")
target_compile_definitions(tempest_player PRIVATE
    TEMPEST_VERSION="${PROJECT_VERSION}"
    TEMPEST_DISCORD_APPLICATION_ID="${TEMPEST_DISCORD_APPLICATION_ID}"
    TEMPEST_ANILIST_CLIENT_ID="${TEMPEST_ANILIST_CLIENT_ID}"
)
target_link_libraries(tempest_player PRIVATE
    tempest_themes
    tempest_images
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::WebView
    tempest_logging
    tempest_settings
    tempest_database
    tempest_media_io
    tempest_filesystem
    tempest_media_controls_win
    shell32
    tempest_application
    tempest_presentation
    tempest_presentationplugin
    tempest_backend_mpv_quick
    tempest_backend_youtube
    tempest_discord
    tempest_extensions
    tempest_covers
    tempest_lyrics
    tempest_anime
    tempest_watch
    tempest_platform_win
)
if(TEMPEST_WITH_SPOTIFY)
    target_compile_definitions(tempest_player PRIVATE TEMPEST_WITH_SPOTIFY)
    target_link_libraries(tempest_player PRIVATE tempest_spotify Qt6::Network)
endif()
tempest_deploy_mpv(tempest_player)
