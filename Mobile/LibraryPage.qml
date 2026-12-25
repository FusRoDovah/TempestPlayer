pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// The user's own files.
Item {
    id: root
    required property var library
    required property var playlists
    required property var player
    required property var videos
    required property var media
    property bool showVideos: false
    readonly property bool allowed: showVideos ? media.videos : media.music
    readonly property bool refused: showVideos ? media.videosRefused : media.musicRefused
    readonly property bool isEmpty: showVideos ? videos.total === 0 : library.trackTotal === 0

    function goBack(): bool {
        if (!showVideos && music.goBack())
            return true;
        if (!showVideos)
            return false;
        showVideos = false;
        return true;
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Style.gap
        RowLayout {
            Layout.fillWidth: true
            PageTitle { Layout.fillWidth: true; text: root.showVideos ? qsTr("Videos") : qsTr("Music"); canGoBack: !root.showVideos && music.isOpen; onBackRequested: root.goBack() }
            BigButton { visible: !music.isOpen || root.showVideos; symbol: root.showVideos ? "music_note" : "movie"; text: root.showVideos ? qsTr("Music") : qsTr("Videos"); onClicked: root.showVideos = !root.showVideos }
            BigButton { visible: root.allowed; symbol: "folder"; Accessible.name: qsTr("Folders"); onClicked: folderSheet.open() }
        }
        AppText { visible: root.library.scanning && root.library.scanTotal > 0; muted: true; text: qsTr("Reading file %1 of %2...").arg(root.library.scanDone).arg(root.library.scanTotal) }
        AppText { visible: text !== ""; Layout.fillWidth: true; color: Style.danger; text: root.library.errorText }

        ColumnLayout {
            visible: !root.allowed || root.isEmpty
            Layout.fillWidth: true
            spacing: Style.gap
            AppText {
                Layout.fillWidth: true
                muted: true
                text: root.allowed ? (root.library.scanning ? qsTr("Looking for files...") : root.showVideos ? qsTr("No videos found. Choose the folders they are in.") : qsTr("No music found. Choose the folders it is in."))
                    : root.refused ? qsTr("TempestPlayer may not read your files. You can allow it in Android's settings, under Permissions.")
                    : qsTr("TempestPlayer needs your permission to find the %1 on this phone. Nothing leaves the phone.").arg(root.showVideos ? qsTr("videos") : qsTr("music"))
            }
            BigButton { visible: !root.allowed && !root.refused; primary: true; symbol: "lock_open"; text: qsTr("Allow"); onClicked: root.showVideos ? root.media.askForVideos() : root.media.askForMusic() }
            BigButton { visible: !root.allowed && root.refused; primary: true; symbol: "settings"; text: qsTr("Open Settings"); onClicked: root.media.openSettings() }
            BigButton { visible: root.allowed && !root.library.scanning; symbol: "folder"; text: qsTr("Choose Folders"); onClicked: folderSheet.open() }
        }
        MusicPart { id: music; visible: !root.showVideos && root.allowed && !root.isEmpty; Layout.fillWidth: true; Layout.fillHeight: true; library: root.library; playlists: root.playlists; player: root.player }
        VideoPart { visible: root.showVideos && root.allowed && !root.isEmpty; Layout.fillWidth: true; Layout.fillHeight: true; library: root.library; videos: root.videos }
        Item { visible: !root.allowed || root.isEmpty; Layout.fillHeight: true }
    }

    Sheet {
        id: folderSheet
        property var choices: []
        title: qsTr("Folders with music and videos")
        onAboutToShow: choices = root.media.folders()
        Repeater {
            model: folderSheet.choices
            Toggle {
                required property var modelData
                readonly property var known: root.library.folders.find(folder => folder.path === modelData.path)
                width: parent?.width ?? 0
                text: modelData.name
                checked: known !== undefined
                onToggled: {
                    if (known)
                        root.library.removeFolder(known.id);
                    else
                        root.library.addFolder("file://" + modelData.path.split("/").map(encodeURIComponent).join("/"));
                    checked = Qt.binding(() => known !== undefined);
                }
            }
        }
        BigButton { width: parent.width; symbol: "refresh"; text: qsTr("Look Again"); enabled: !root.library.scanning; onClicked: root.library.rescan() }
    }
}
