import QtQuick
import QtQuick.Controls.Basic
import Tempest.Video

// The picture with its controls. A tap shows or hides them.
Rectangle {
    id: root
    required property var player
    required property var tracks
    required property var videos
    property bool controls: true
    signal backRequested()
    signal subtitleStyleRequested()

    color: "black"
    onEnabledChanged: { controls = true; if (!enabled) trackSheet.close(); }

    Timer { id: rest; interval: 3500; running: root.enabled && root.controls && root.player.playing && !seek.pressed && Style.openSheet === null; onTriggered: root.controls = false }

    VideoSurface { anchors.fill: parent }

    MouseArea { anchors.fill: parent; onClicked: root.controls = !root.controls }

    BusyIndicator { anchors.centerIn: parent; running: root.player.busy; visible: running; palette.dark: Style.accent }

    Item {
        anchors.fill: parent
        visible: root.controls || !root.player.playing

        Rectangle {
            width: parent.width
            height: 56 + root.SafeArea.margins.top
            color: "#B0080F11"
            BigButton {
                id: back
                anchors { left: parent.left; leftMargin: root.SafeArea.margins.left + 4; bottom: parent.bottom; bottomMargin: 4 }
                symbol: "arrow_back"
                Accessible.name: qsTr("Back")
                onClicked: root.backRequested()
            }
            AppText {
                anchors { left: back.right; leftMargin: 8; right: menu.left; rightMargin: 8; verticalCenter: back.verticalCenter }
                text: root.player.title
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
                font { family: Style.headline; pixelSize: 17 }
            }
            BigButton {
                id: menu
                anchors { right: parent.right; rightMargin: root.SafeArea.margins.right + 4; bottom: parent.bottom; bottomMargin: 4 }
                symbol: "subtitles"
                Accessible.name: qsTr("Audio and subtitles")
                onClicked: trackSheet.open()
            }
        }
        Row {
            anchors.centerIn: parent
            visible: !root.player.busy && root.videos.upNext === ""
            spacing: 24
            BigButton { width: 64; height: 64; symbolSize: 38; symbol: "skip_previous"; visible: root.videos.hasPrevious || root.videos.hasNext; enabled: root.videos.hasPrevious; onClicked: root.videos.playPrevious(); Accessible.name: qsTr("Previous episode") }
            BigButton { width: 64; height: 64; symbolSize: 38; symbol: "replay_10"; onClicked: root.player.seekBy(-10000); Accessible.name: qsTr("Back 10 seconds") }
            BigButton { width: 64; height: 64; symbolSize: 52; symbol: root.player.playing ? "pause" : "play_arrow"; onClicked: root.player.togglePlay(); Accessible.name: qsTr("Play or pause") }
            BigButton { width: 64; height: 64; symbolSize: 38; symbol: "forward_10"; onClicked: root.player.seekBy(10000); Accessible.name: qsTr("Forward 10 seconds") }
            BigButton { width: 64; height: 64; symbolSize: 38; symbol: "skip_next"; visible: root.videos.hasPrevious || root.videos.hasNext; enabled: root.videos.hasNext; onClicked: root.videos.playNext(); Accessible.name: qsTr("Next episode") }
        }
        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 64 + root.SafeArea.margins.bottom
            color: "#B0080F11"
            Row {
                x: root.SafeArea.margins.left + Style.gap
                y: 8
                width: parent.width - x - root.SafeArea.margins.right - Style.gap
                height: Style.touch
                spacing: Style.gap
                AppText { width: 62; anchors.verticalCenter: parent.verticalCenter; text: Style.time(seek.pressed ? seek.value : root.player.position); font.pixelSize: 14 }
                Slider {
                    id: seek
                    width: parent.width - 2 * 62 - 2 * Style.gap
                    height: Style.touch
                    enabled: root.player.duration > 0
                    to: Math.max(1, root.player.duration)
                    palette { dark: Style.accent; midlight: Style.outline }
                    onPressedChanged: if (!pressed) root.player.seek(value)
                    Binding { target: seek; property: "value"; value: root.player.position; when: !seek.pressed }
                    Accessible.name: qsTr("Position")
                }
                AppText { width: 62; anchors.verticalCenter: parent.verticalCenter; text: Style.time(root.player.duration); muted: true }
            }
        }
    }
    AppText {
        anchors { centerIn: parent; verticalCenterOffset: 80 }
        width: parent.width - 48
        horizontalAlignment: Text.AlignHCenter
        text: root.player.errorText
        color: Style.danger
    }

    // The next episode is about to start.
    Rectangle {
        visible: root.videos.upNext !== ""
        anchors { right: parent.right; bottom: parent.bottom; rightMargin: root.SafeArea.margins.right + 16; bottomMargin: root.SafeArea.margins.bottom + 80 }
        width: 320
        height: next.implicitHeight + 24
        radius: Style.radius
        color: Style.surface
        Column {
            id: next
            x: 12; y: 12
            width: parent.width - 24
            spacing: 8
            AppText { width: parent.width; muted: true; text: qsTr("Next in %1").arg(root.videos.countdown) }
            AppText { width: parent.width; text: root.videos.upNext; maximumLineCount: 2; elide: Text.ElideRight }
            Row {
                spacing: 8
                BigButton { text: qsTr("Play Now"); primary: true; onClicked: root.videos.playNext() }
                BigButton { text: qsTr("Cancel"); onClicked: root.videos.cancelUpNext() }
            }
        }
    }

    Sheet {
        id: trackSheet
        title: qsTr("Audio and subtitles")
        contentSpacing: 8
        AppText { text: qsTr("Audio"); color: Style.accent }
        ChoiceList { options: root.tracks.audioTracks; current: root.tracks.audioTrack; onSelected: value => root.tracks.audioTrack = value }
        AppText { visible: root.tracks.audioTracks.length < 2; width: parent.width; muted: true; text: qsTr("This stream has no other language. Another stream may have one.") }
        AppText { text: qsTr("Subtitles"); color: Style.accent }
        ChoiceList { options: root.tracks.subtitleTracks; current: root.tracks.subtitleTrack; onSelected: value => root.tracks.subtitleTrack = value }
        AppText { visible: root.tracks.subtitleTracks.length < 2; width: parent.width; muted: true; text: qsTr("This stream has no subtitles. The OpenSubtitles addon adds some to most films and series.") }
        Row {
            visible: root.tracks.subtitleTrack > 0
            spacing: 8
            BigButton { symbol: "remove"; Accessible.name: qsTr("Subtitles earlier"); onClicked: root.tracks.subtitleDelay -= 250 }
            AppText { anchors.verticalCenter: parent.verticalCenter; muted: true; text: qsTr("Delay: %1 s").arg((root.tracks.subtitleDelay / 1000).toFixed(2)) }
            BigButton { symbol: "add"; Accessible.name: qsTr("Subtitles later"); onClicked: root.tracks.subtitleDelay += 250 }
        }
        BigButton {
            width: parent.width
            symbol: "format_size"
            text: qsTr("How subtitles look")
            onClicked: { trackSheet.close(); root.subtitleStyleRequested(); }
        }
    }
}
