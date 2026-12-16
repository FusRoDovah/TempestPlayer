tempest_add_layer(tempest_presentation ControllersQml.h)
target_link_libraries(tempest_presentation PUBLIC tempest_core tempest_application Qt6::Quick)

set_source_files_properties(Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(tempest_presentation
    URI Tempest.Ui
    QML_FILES
        ActionButton.qml
        CardList.qml
        CardRow.qml
        ConfirmDialog.qml
        CoverArt.qml
        EmptyHint.qml
        GroupCard.qml
        HistoryPage.qml
        HomePage.qml
        Icon.qml
        IconButton.qml
        MenuEntry.qml
        MiniPlayer.qml
        MusicPage.qml
        NameDialog.qml
        NavItem.qml
        Ornaments.qml
        PageHeader.qml
        Panel.qml
        PlaylistsPage.qml
        QueuePage.qml
        Scroller.qml
        SearchField.qml
        SeekBar.qml
        SelectBox.qml
        SettingsPage.qml
        Shell.qml
        Sidebar.qml
        SpeedBox.qml
        SquareButton.qml
        TabStrip.qml
        Theme.qml
        Toast.qml
        TrackMenu.qml
        TrackRow.qml
        ValueSlider.qml
        VideoPage.qml
        VolumeControl.qml
    RESOURCES
        Fonts/MaterialSymbolsOutlined.ttf
        Fonts/SpaceGrotesk.ttf
        Fonts/SpaceMono-Bold.ttf
        Fonts/SpaceMono-Regular.ttf
        Fonts/Ubuntu-Medium.ttf
        Fonts/Ubuntu-Regular.ttf
        Images/logo.svg
        Images/magic-circle.svg
        Images/slime.svg
)
