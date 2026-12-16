import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    required property PlaybackController player
    required property PlaylistController playlists
    required property url artwork
    readonly property bool isFavorite: playlists.favoritesRevision >= 0 && playlists.isFavorite(player.trackId)
    signal expandRequested()
    signal queueRequested()

    implicitHeight: 72
    color: Theme.surfaceLowest

    Rectangle { width: parent.width; height: 1; color: Theme.outlineVariant }

    RowLayout {
        anchors { fill: parent; leftMargin: Theme.lg; rightMargin: Theme.lg }
        spacing: Theme.lg

        RowLayout {
            Layout.preferredWidth: 256
            Layout.fillWidth: true
            Layout.maximumWidth: 256
            spacing: Theme.md

            CoverArt {
                implicitWidth: 40; implicitHeight: 40
                color: Theme.selected
                source: root.artwork
                placeholder: root.player.hasVideo ? "movie" : "album"
            }
            Column {
                Layout.fillWidth: true
                Text {
                    width: parent.width
                    text: root.player.title
                    elide: Text.ElideRight
                    font { family: Theme.headline; pixelSize: 15; variableAxes: ({ "wght": 600 }) }
                    color: Theme.text
                }
                Text {
                    width: parent.width
                    visible: text !== ""
                    text: root.player.artist
                    elide: Text.ElideRight
                    font { family: Theme.body; pixelSize: 12 }
                    color: Theme.textMuted
                }
            }
            IconButton {
                visible: root.player.trackId !== ""
                label: root.isFavorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
                icon.name: "favorite"
                active: root.isFavorite
                onClicked: root.playlists.setFavorite(root.player.trackId, !root.isFavorite)
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.maximumWidth: 576
            Layout.alignment: Qt.AlignCenter
            spacing: 0

            Row {
                Layout.alignment: Qt.AlignHCenter
                spacing: Theme.md
                IconButton {
                    anchors.verticalCenter: parent.verticalCenter
                    label: root.player.shuffle ? qsTr("Shuffle is on") : qsTr("Shuffle is off")
                    icon.name: "shuffle"
                    active: root.player.shuffle
                    onClicked: root.player.shuffle = !root.player.shuffle
                }
                IconButton { anchors.verticalCenter: parent.verticalCenter; label: qsTr("Previous"); icon.name: "skip_previous"; onClicked: root.player.previous() }
                IconButton {
                    primary: true
                    label: root.player.playing ? qsTr("Pause") : qsTr("Play")
                    icon.name: root.player.playing ? "pause" : "play_arrow"
                    onClicked: root.player.togglePlay()
                }
                IconButton { anchors.verticalCenter: parent.verticalCenter; label: qsTr("Next"); icon.name: "skip_next"; enabled: root.player.hasNext; onClicked: root.player.next() }
                IconButton {
                    anchors.verticalCenter: parent.verticalCenter
                    readonly property int mode: root.player.repeat
                    label: mode === PlaybackController.RepeatOne ? qsTr("Repeating this track")
                         : mode === PlaybackController.RepeatAll ? qsTr("Repeating the queue") : qsTr("Repeat is off")
                    icon.name: mode === PlaybackController.RepeatOne ? "repeat_one" : "repeat"
                    active: mode !== PlaybackController.RepeatOff
                    onClicked: root.player.repeat = (mode + 1) % 3
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.sm
                Text {
                    text: Theme.formatTime(seekBar.shownPosition)
                    font { family: Theme.mono; pixelSize: 11 }
                    color: Theme.textMuted
                }
                SeekBar { id: seekBar; Layout.fillWidth: true; player: root.player }
                Text {
                    text: Theme.formatTime(root.player.duration)
                    font { family: Theme.mono; pixelSize: 11 }
                    color: Theme.textMuted
                }
            }
        }

        Row {
            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
            spacing: Theme.sm
            VolumeControl { anchors.verticalCenter: parent.verticalCenter; player: root.player; compact: root.width < 720 }
            IconButton {
                anchors.verticalCenter: parent.verticalCenter
                label: qsTr("Open queue")
                icon.name: "queue_music"
                onClicked: root.queueRequested()
            }
            IconButton {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.player.hasVideo
                label: qsTr("Show video")
                icon.name: "open_in_full"
                onClicked: root.expandRequested()
            }
        }
    }
}
