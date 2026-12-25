pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The track that plays, with everything to control it, and what comes next.
Rectangle {
    id: root
    required property var player
    required property var library
    required property var playlists
    property bool showQueue: false
    readonly property bool isWide: width > height
    readonly property bool isFavorite: playlists.favoritesRevision >= 0 && player.trackId !== "" && playlists.isFavorite(player.trackId)
    signal backRequested()
    color: Style.background

    MouseArea { anchors.fill: parent } // Nothing below reacts.

    ColumnLayout {
        anchors {
            fill: parent
            topMargin: root.SafeArea.margins.top
            bottomMargin: root.SafeArea.margins.bottom + Style.gap
            leftMargin: root.SafeArea.margins.left + Style.gap
            rightMargin: root.SafeArea.margins.right + Style.gap
        }
        RowLayout {
            Layout.fillWidth: true
            PageTitle { Layout.fillWidth: true; canGoBack: true; text: root.showQueue ? qsTr("Queue") : ""; onBackRequested: root.backRequested() }
            BigButton { symbol: root.showQueue ? "album" : "queue_music"; Accessible.name: root.showQueue ? qsTr("Cover") : qsTr("Queue"); onClicked: root.showQueue = !root.showQueue }
            BigButton { symbol: "more_vert"; Accessible.name: qsTr("More"); onClicked: menu.ask(root.player.title, [root.player.trackId], -1) }
        }
        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: root.isWide ? 2 : 1
            columnSpacing: 24
            rowSpacing: Style.gap
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                Rectangle {
                    visible: !root.showQueue
                    anchors.centerIn: parent
                    width: Math.min(parent.width, parent.height, 480); height: width
                    radius: Style.radius
                    color: Style.surface
                    Text { anchors.centerIn: parent; visible: cover.status !== Image.Ready; text: "music_note"; font { family: Style.icons; pixelSize: 96 } color: Style.outline }
                    Image { id: cover; anchors.fill: parent; source: root.library.artworkUrl(root.player.artworkKey); fillMode: Image.PreserveAspectFit; asynchronous: true }
                }
                ListView {
                    id: queue
                    visible: root.showQueue
                    anchors.fill: parent
                    clip: true
                    model: visible ? root.player.queue : null
                    onVisibleChanged: if (visible) Qt.callLater(() => positionViewAtIndex(root.player.queue.currentIndex, ListView.Beginning))
                    delegate: TrackRow {
                        required property int index
                        required property var model
                        width: queue.width
                        title: model.title
                        details: [model.artist, Style.time(model.durationMs)].filter(part => part !== "").join(" · ")
                        cover: root.library.artworkUrl(model.artworkKey)
                        current: index === root.player.queue.currentIndex
                        symbol: "close"
                        symbolName: qsTr("Remove from the queue")
                        onClicked: root.player.playQueueRow(index)
                        onMore: root.player.removeFromQueue(index)
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                spacing: 4
                RowLayout {
                    Layout.fillWidth: true
                    ColumnLayout {
                        spacing: 2
                        AppText { Layout.fillWidth: true; text: root.player.title; maximumLineCount: 2; elide: Text.ElideRight; font { family: Style.headline; pixelSize: 22 } }
                        AppText { Layout.fillWidth: true; visible: text !== ""; text: [root.player.artist, root.player.album].filter(part => part !== "").join(" · "); muted: true; maximumLineCount: 2; elide: Text.ElideRight }
                        AppText { Layout.fillWidth: true; visible: text !== ""; text: root.player.errorText || root.player.quality; color: root.player.errorText ? Style.danger : Style.textMuted; font.pixelSize: 12 }
                    }
                    BigButton { symbol: root.isFavorite ? "heart_check" : "favorite"; checked: root.isFavorite; Accessible.name: root.isFavorite ? qsTr("Remove from Favorites") : qsTr("Add to Favorites"); onClicked: root.playlists.setFavorite(root.player.trackId, !root.isFavorite) }
                }
                Slider {
                    id: seek
                    Layout.fillWidth: true
                    implicitHeight: 40
                    enabled: root.player.duration > 0
                    to: Math.max(1, root.player.duration)
                    palette { dark: Style.accent; midlight: Style.outline }
                    onPressedChanged: if (!pressed) root.player.seek(value)
                    Binding { target: seek; property: "value"; value: root.player.position; when: !seek.pressed }
                    Accessible.name: qsTr("Position")
                }
                RowLayout {
                    AppText { text: Style.time(seek.pressed ? seek.value : root.player.position); muted: true }
                    Item { Layout.fillWidth: true }
                    AppText { text: Style.time(root.player.duration); muted: true }
                }
                RowLayout {
                    Layout.fillWidth: true
                    component Space: Item { Layout.fillWidth: true }
                    BigButton { symbol: root.player.shuffle ? "shuffle_on" : "shuffle"; Accessible.name: qsTr("Shuffle"); Accessible.checked: root.player.shuffle; onClicked: root.player.shuffle = !root.player.shuffle }
                    Space {}
                    BigButton { implicitWidth: 60; implicitHeight: 60; symbolSize: 40; symbol: "skip_previous"; Accessible.name: qsTr("Previous track"); onClicked: root.player.previous() }
                    BigButton { implicitWidth: 76; implicitHeight: 76; symbolSize: 60; symbol: root.player.playing ? "pause_circle" : "play_circle"; Accessible.name: qsTr("Play or pause"); onClicked: root.player.togglePlay() }
                    BigButton { implicitWidth: 60; implicitHeight: 60; symbolSize: 40; symbol: "skip_next"; enabled: root.player.hasNext; Accessible.name: qsTr("Next track"); onClicked: root.player.next() }
                    Space {}
                    // Off, all, one, as in PlaybackController.Repeat.
                    BigButton { symbol: ["repeat", "repeat_on", "repeat_one_on"][root.player.repeat]; Accessible.name: [qsTr("Repeat: off"), qsTr("Repeat: all"), qsTr("Repeat: this track")][root.player.repeat]; onClicked: root.player.repeat = (root.player.repeat + 1) % 3 }
                }
            }
        }
    }
    TrackMenu { id: menu; playlists: root.playlists }
}
