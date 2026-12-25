qt_add_executable(tempest_mobile main.cpp PhoneMedia.cpp PhoneMedia.h PhoneScreen.h)
set_source_files_properties(Style.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(tempest_mobile
    URI Tempest.Mobile
    QML_FILES
        AddonsPage.qml
        AppText.qml
        BigButton.qml
        BrowsePage.qml
        CastSheet.qml
        RelatedSheet.qml
        Chip.qml
        ChoiceList.qml
        ColorRow.qml
        Cover.qml
        ExtensionsPage.qml
        Field.qml
        HomePage.qml
        ItemPage.qml
        LibraryPage.qml
        ListRow.qml
        Main.qml
        MiniPlayer.qml
        MusicPart.qml
        NowPlaying.qml
        OptionsSheet.qml
        PageTitle.qml
        PlayerPage.qml
        SettingsPage.qml
        Sheet.qml
        SourcesPage.qml
        Style.qml
        SubtitleSheet.qml
        Toggle.qml
        TrackMenu.qml
        TrackRow.qml
        ValueSlider.qml
        VideoPart.qml
)
qt_add_resources(tempest_mobile fonts PREFIX /tempest BASE ../Presentation FILES
    ../Presentation/Fonts/MaterialSymbolsOutlined.ttf
    ../Presentation/Fonts/SpaceGrotesk.ttf
    ../Presentation/Fonts/Ubuntu-Regular.ttf
)
# The licences have to come with the app.
file(GLOB licences RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" ../third_party/licenses/* ../Presentation/Fonts/Licenses/*)
qt_add_resources(tempest_mobile licences PREFIX /tempest/licences BASE .. FILES ../THIRD_PARTY_LICENSES.md ${licences})
target_compile_definitions(tempest_mobile PRIVATE
    TEMPEST_VERSION="${PROJECT_VERSION}"
    TEMPEST_ANILIST_CLIENT_ID="60868" # The same as in App/CMakeLists.txt; not a secret.
)
target_link_libraries(tempest_mobile PRIVATE
    Qt6::Quick
    Qt6::QuickControls2
    tempest_anime
    tempest_application
    tempest_backend_mpv_quick
    tempest_database
    tempest_extensions
    tempest_logging
    tempest_media_controls_android
    tempest_media_io
    tempest_platform_android
    tempest_settings
)

# Android only installs an update whose number is not lower.
math(EXPR version_code "${PROJECT_VERSION_MAJOR} * 10000 + ${PROJECT_VERSION_MINOR} * 100 + ${PROJECT_VERSION_PATCH}")

get_target_property(mpv_library mpv::mpv IMPORTED_LOCATION)
get_target_property(crypto_library OpenSSL::Crypto IMPORTED_LOCATION)
get_target_property(ssl_library OpenSSL::SSL IMPORTED_LOCATION)
set_target_properties(tempest_mobile PROPERTIES
    OUTPUT_NAME TempestPlayer
    QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
    QT_ANDROID_PACKAGE_NAME io.github.fusrodovah.tempestplayer
    QT_ANDROID_APP_NAME TempestPlayer
    QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
    QT_ANDROID_VERSION_CODE ${version_code}
    QT_ANDROID_MIN_SDK_VERSION 28
    QT_ANDROID_LEGACY_PACKAGING TRUE # Compresses the libraries: a third of the size to send.
    QT_ANDROID_EXTRA_LIBS "${mpv_library};${crypto_library};${ssl_library}"
)
