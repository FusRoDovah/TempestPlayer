pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: root

    required property PlaybackController player
    signal saveRequested(var trackIds)

    readonly property int count: player.queue.count

    PageHeader {
        id: header
        width: parent.width
        icon: "queue_music"
        title: qsTr("Play Queue")
        details: root.count === 0 ? "" : (root.count === 1 ? qsTr("1 track") : qsTr("%1 tracks").arg(root.count))
                                         + " · " + Theme.formatTime(root.player.queue.totalMs)
        ActionButton {
            large: true
            primary: true
            enabled: root.count > 0
            text: qsTr("Save as Playlist")
            icon.name: "playlist_add"
            onClicked: root.saveRequested(root.player.queue.trackIds())
        }
        ActionButton {
            large: true
            danger: true
            enabled: root.count > 0
            text: qsTr("Clear Queue")
            icon.name: "delete_sweep"
            onClicked: root.player.clearQueue()
        }
    }
    Text {
        id: hint
        anchors { left: parent.left; top: header.bottom; margins: Theme.lg }
        visible: root.count > 1
        text: qsTr("Drag the handles or use the arrows to reorder tracks.")
        font { family: Theme.body; pixelSize: 12 }
        color: Theme.textMuted
    }
    CardList {
        id: list
        anchors { left: parent.left; top: hint.bottom; bottom: parent.bottom; margins: Theme.lg; topMargin: Theme.md }
        width: Math.min(896, parent.width - 2 * Theme.lg)
        model: root.player.queue
        delegate: CardRow {
            required property int index
            required property string artist
            required artists
            required property string quality
            required property real durationMs

            width: list.width - Theme.md
            position: index
            total: root.count
            current: index === root.player.queue.currentIndex
            details: (current ? [root.player.playing ? qsTr("Now Playing") : qsTr("Paused")] : []).concat([artist, quality]).filter(part => part !== "").join(" · ")
            trailing: Theme.formatTime(durationMs)
            removeLabel: qsTr("Remove from queue")
            onClicked: root.player.playQueueRow(index)
            onMoveRequested: to => root.player.moveInQueue(index, to)
            onRemoveRequested: root.player.removeFromQueue(index)
        }
        // Show what is playing when the page opens.
        onVisibleChanged: if (visible) positionViewAtIndex(root.player.queue.currentIndex, ListView.Center)
    }
    EmptyHint {
        anchors.centerIn: parent
        visible: root.count === 0
        icon: "queue_music"
        title: qsTr("The queue is empty")
        text: qsTr("Play an album or playlist, or right-click a track and choose \"Add to Queue\".")
    }
}
