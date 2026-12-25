import QtQuick
import QtQuick.Controls.Basic

// The music that plays, above the bar at the bottom. A tap shows more.
AbstractButton {
    id: root
    required property var player
    required property var library
    implicitHeight: 64
    Accessible.name: qsTr("Now playing: %1").arg(player.title)
    background: Rectangle {
        color: Style.surfaceHigh
        Rectangle { height: 2; width: parent.width * Math.min(1, root.player.position / Math.max(1, root.player.duration)); color: Style.accent }
    }
    contentItem: Item {
        Image { id: cover; x: 8; anchors.verticalCenter: parent.verticalCenter; width: 48; height: 48; source: root.library.artworkUrl(root.player.artworkKey); sourceSize: Qt.size(144, 144); fillMode: Image.PreserveAspectCrop; asynchronous: true }
        Text { anchors.centerIn: cover; visible: cover.status !== Image.Ready; text: "music_note"; font { family: Style.icons; pixelSize: 28 } color: Style.outline }
        Column {
            anchors { left: cover.right; leftMargin: Style.gap; right: buttons.left; verticalCenter: parent.verticalCenter }
            AppText { width: parent.width; text: root.player.title; wrapMode: Text.NoWrap; elide: Text.ElideRight }
            AppText { width: parent.width; visible: text !== ""; text: root.player.artist; muted: true; wrapMode: Text.NoWrap; elide: Text.ElideRight; font.pixelSize: 13 }
        }
        Row {
            id: buttons
            anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
            BigButton { symbolSize: 32; symbol: root.player.playing ? "pause" : "play_arrow"; Accessible.name: qsTr("Play or pause"); onClicked: root.player.togglePlay() }
            BigButton { symbolSize: 28; symbol: "skip_next"; enabled: root.player.hasNext; Accessible.name: qsTr("Next track"); onClicked: root.player.next() }
        }
    }
}
