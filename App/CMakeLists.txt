qt_add_executable(tempest_player main.cpp)
if(WIN32)
    enable_language(RC)
    target_sources(tempest_player PRIVATE Icon/TempestPlayer.rc)
endif()

qt_add_qml_module(tempest_player
    URI Tempest.App
    QML_FILES Main.qml YouTubeView.qml
)

set_target_properties(tempest_player PROPERTIES
    OUTPUT_NAME TempestPlayer
    WIN32_EXECUTABLE ON
)

# Public; it only names the application to Discord.
set(TEMPEST_DISCORD_APPLICATION_ID "1582917569340506174" CACHE STRING "Discord application for Rich Presence")
target_compile_definitions(tempest_player PRIVATE
    TEMPEST_VERSION="${PROJECT_VERSION}"
    TEMPEST_DISCORD_APPLICATION_ID="${TEMPEST_DISCORD_APPLICATION_ID}"
)
target_link_libraries(tempest_player PRIVATE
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
)
tempest_deploy_mpv(tempest_player)
