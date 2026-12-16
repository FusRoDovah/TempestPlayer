import QtQuick
import QtQuick.Dialogs

// The whole window: sidebar, current page and mini player.
Item {
    id: root

    required property PlaybackController player
    required property LibraryController library
    property bool fullscreen: false
    property string page: "home"
    /// Where the video picture belongs right now. It stays loaded, hidden
    /// behind the page, while another page is open.
    readonly property Item videoHost: page === "video" ? videoPage.stage : hiddenHost

    signal fullscreenRequested(bool fullscreen)

    focus: true
    Keys.onPressed: event => {
        event.accepted = true;
        if (event.key === Qt.Key_Space)
            player.togglePlay();
        else if (event.key === Qt.Key_Left)
            player.seekBy(-5000);
        else if (event.key === Qt.Key_Right)
            player.seekBy(5000);
        else if (event.key === Qt.Key_Up)
            player.volume = player.volume + 0.05;
        else if (event.key === Qt.Key_Down)
            player.volume = player.volume - 0.05;
        else if (event.key === Qt.Key_M)
            player.muted = !player.muted;
        else if (event.key === Qt.Key_F && page === "video")
            fullscreenRequested(!fullscreen);
        else if (event.key === Qt.Key_Escape && fullscreen)
            fullscreenRequested(false);
        else
            event.accepted = false;
        videoPage.wake();
    }
    Shortcut { sequences: [StandardKey.Open]; onActivated: fileDialog.open() }

    Connections {
        target: root.player
        function onHasVideoChanged() {
            if (root.player.hasVideo)
                root.page = "video";
        }
        function onFinished() { root.fullscreenRequested(false); }
    }

    Item { id: hiddenHost; anchors.fill: parent }
    Rectangle { anchors.fill: parent; color: Theme.background }
    Ornaments {
        anchors.fill: parent
        visible: root.page !== "video"
        animated: visible && Qt.application.state === Qt.ApplicationActive
    }

    Sidebar {
        id: sidebar
        visible: root.page !== "video"
        height: parent.height
        page: root.page
        hasVideo: root.player.hasVideo
        onPageRequested: page => {
            root.page = page;
            root.forceActiveFocus();
        }
    }
    Item {
        id: pageArea
        anchors {
            left: sidebar.right; right: parent.right
            top: parent.top; bottom: miniPlayer.visible ? miniPlayer.top : parent.bottom
        }
    }
    HomePage {
        visible: root.page === "home"
        anchors.fill: pageArea
        hasMusic: root.library.trackTotal > 0
        onOpenRequested: fileDialog.open()
        onMusicRequested: root.page = "music"
    }
    MusicPage {
        visible: root.page === "music"
        anchors.fill: pageArea
        library: root.library
        player: root.player
        onAddFolderRequested: folderDialog.open()
    }
    SettingsPage {
        visible: root.page === "settings"
        anchors.fill: pageArea
        library: root.library
        onAddFolderRequested: folderDialog.open()
    }
    MiniPlayer {
        id: miniPlayer
        visible: root.page !== "video" && root.player.hasMedia
        anchors { left: sidebar.right; right: parent.right; bottom: parent.bottom }
        player: root.player
        artwork: root.library.artworkUrl(root.player.artworkKey)
        onExpandRequested: root.page = "video"
    }
    VideoPage {
        id: videoPage
        visible: root.page === "video"
        anchors.fill: parent
        player: root.player
        fullscreen: root.fullscreen
        onBackRequested: root.page = "home"
        onFullscreenRequested: fullscreen => root.fullscreenRequested(fullscreen)
    }

    Rectangle {
        visible: errorLabel.text !== ""
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 72 }
        width: Math.min(errorLabel.implicitWidth + 2 * Theme.md, parent.width - 2 * Theme.lg)
        height: errorLabel.height + 2 * Theme.sm
        radius: Theme.radius
        color: Theme.errorContainer
        Text {
            id: errorLabel
            anchors.centerIn: parent
            width: Math.min(implicitWidth, root.width - 2 * Theme.lg - 2 * Theme.md)
            wrapMode: Text.Wrap
            text: root.player.errorText || root.library.errorText
            font { family: Theme.body; pixelSize: 14 }
            color: Theme.textOnError
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
    }

    DropArea {
        id: dropArea
        anchors.fill: parent
        onEntered: drag => drag.accepted = drag.hasUrls
        onDropped: drop => root.player.open(drop.urls[0])
        Rectangle {
            anchors { fill: parent; margins: Theme.sm }
            visible: dropArea.containsDrag
            radius: Theme.radiusLarge
            color: "#3300E5FF"
            border { width: 2; color: Theme.accent }
        }
    }
    FolderDialog {
        id: folderDialog
        title: qsTr("Choose a music folder")
        onAccepted: root.library.addFolder(selectedFolder)
    }
    FileDialog {
        id: fileDialog
        title: qsTr("Open a music or video file")
        nameFilters: [
            qsTr("Music and video") + " (*.flac *.mp3 *.wav *.m4a *.aac *.opus *.ogg *.mkv *.mp4 *.webm *.avi *.mov)",
            qsTr("All files") + " (*)"
        ]
        onAccepted: root.player.open(selectedFile)
    }
}
