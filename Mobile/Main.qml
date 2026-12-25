pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Five pages with a bar to switch between them. A title and the player cover them.
ApplicationWindow {
    id: window
    required property var player
    required property var tracks
    required property var subtitleStyle
    required property var videos
    required property var library
    required property var playlists
    required property var media
    required property var extensions
    required property var stremio
    required property var cast
    required property var related
    required property var animeSync
    required property var phone
    property bool playing: false
    property bool nowPlaying: false
    property int page: 0
    /// Music from the library, also after a restart.
    readonly property bool hasMusic: !playing && player.trackId !== ""
    property string noticeText
    readonly property bool hasItem: extensions.item !== null && extensions.item !== undefined

    onPlayingChanged: {
        phone.setWatching(playing);
        visibility = playing ? Window.FullScreen : Window.AutomaticVisibility;
    }

    visible: true
    title: "TempestPlayer"
    color: Style.background
    // The pages keep clear of the camera and the system bars by themselves.
    topPadding: 0
    bottomPadding: 0
    leftPadding: 0
    rightPadding: 0
    flags: Qt.Window | Qt.ExpandedClientAreaHint | Qt.NoTitleBarBackgroundHint

    /// One step at a time: menus, the player, the title, then the pages.
    function goBack(): bool {
        if (Style.openSheet) {
            Style.openSheet.close();
        } else if (playing) {
            videos.cancelUpNext();
            player.stop();
            playing = false;
        } else if (nowPlaying) {
            nowPlaying = false;
        } else if (hasItem) {
            extensions.closeItem();
        } else if (page === 2 && libraryPage.goBack() || page === 3 && sources.goBack()) {
            return true;
        } else if (page !== 0) {
            page = 0;
        } else {
            return false;
        }
        return true;
    }
    function showNotice(text: string): void {
        noticeText = text;
        notice.restart();
    }

    onClosing: close => { close.accepted = false; if (!goBack()) phone.leave(); }
    Shortcut {
        sequences: ["Back"]
        context: Qt.ApplicationShortcut
        onActivated: { if (!window.goBack()) window.phone.leave(); }
    }

    Connections {
        target: window.extensions
        function onPlayRequested() { window.playing = true; }
        function onNotice(text) { window.showNotice(text); }
    }
    Connections { target: window.videos; function onOpenRequested() { window.nowPlaying = false; window.playing = true; } }
    Connections { target: window.playlists; function onNotice(text) { window.showNotice(text); } }
    Connections { target: window.stremio; function onNotice(text) { window.showNotice(text); } }
    Connections { target: window.animeSync; function onNotice(text) { window.showNotice(text); } }
    Timer { id: notice; interval: 4000; onTriggered: window.noticeText = "" }

    ColumnLayout {
        visible: !window.playing && !window.hasItem
        anchors { fill: parent; topMargin: window.SafeArea.margins.top; leftMargin: window.SafeArea.margins.left; rightMargin: window.SafeArea.margins.right }
        spacing: 0
        Item {
            id: pages
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: Style.gap
            Layout.rightMargin: Style.gap
            HomePage { visible: window.page === 0; anchors.fill: parent; extensions: window.extensions; onBrowseRequested: window.page = 1 }
            BrowsePage { id: browsePage; visible: window.page === 1; anchors.fill: parent; extensions: window.extensions; onSourcesRequested: window.page = 3 }
            LibraryPage { id: libraryPage; visible: window.page === 2; anchors.fill: parent; library: window.library; playlists: window.playlists; player: window.player; videos: window.videos; media: window.media }
            SourcesPage { id: sources; visible: window.page === 3; anchors.fill: parent; extensions: window.extensions; stremio: window.stremio }
            SettingsPage { visible: window.page === 4; anchors.fill: parent; videos: window.videos; animeSync: window.animeSync; extensions: window.extensions; onSubtitlesRequested: subtitleSheet.open() }
        }
        MiniPlayer { visible: window.hasMusic && !Qt.inputMethod.visible; Layout.fillWidth: true; player: window.player; library: window.library; onClicked: window.nowPlaying = true }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 64 + window.SafeArea.margins.bottom
            visible: !Qt.inputMethod.visible
            color: Style.surface
            Row {
                width: parent.width
                height: 64
                Repeater {
                    model: [{ text: qsTr("Home"), symbol: "home" }, { text: qsTr("Browse"), symbol: "travel_explore" },
                            { text: qsTr("Library"), symbol: "library_music" }, { text: qsTr("Sources"), symbol: "extension" }, { text: qsTr("Settings"), symbol: "settings" }]
                    AbstractButton {
                        id: tab
                        required property int index
                        required property var modelData
                        readonly property color ink: window.page === index ? Style.accent : Style.textMuted
                        width: parent.width / 5
                        height: 64
                        Accessible.name: modelData.text
                        contentItem: Item {
                            Text { anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 8 } text: tab.modelData.symbol; font { family: Style.icons; pixelSize: 26 } color: tab.ink }
                            AppText { anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 7 } text: tab.modelData.text; font.pixelSize: 12; color: tab.ink }
                        }
                        onClicked: window.page = index
                    }
                }
            }
        }
    }

    ItemPage {
        visible: window.hasItem && !window.playing
        anchors.fill: parent
        extensions: window.extensions
        cast: window.cast
        related: window.related
        onBackRequested: window.goBack()
        onSearchRequested: title => { window.page = 1; browsePage.find(title); }
    }

    NowPlaying { visible: window.nowPlaying && window.hasMusic; anchors.fill: parent; player: window.player; library: window.library; playlists: window.playlists; onBackRequested: window.goBack() }

    // Always there, because the picture has to exist before a file is loaded.
    PlayerPage {
        id: playerPage
        anchors.fill: parent
        opacity: window.playing ? 1 : 0
        enabled: window.playing
        player: window.player
        tracks: window.tracks
        videos: window.videos
        onBackRequested: window.goBack()
        onSubtitleStyleRequested: subtitleSheet.open()
    }
    SubtitleSheet { id: subtitleSheet; look: window.subtitleStyle }

    Rectangle {
        visible: window.noticeText !== ""
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: window.SafeArea.margins.bottom + 80 }
        width: Math.min(parent.width - 32, noticeLabel.implicitWidth + 32)
        height: noticeLabel.height + 20
        radius: Style.radius
        color: Style.surfaceHigh
        AppText { id: noticeLabel; anchors.centerIn: parent; width: Math.min(implicitWidth, window.width - 64); text: window.noticeText }
    }
}
