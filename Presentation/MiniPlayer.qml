import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    required property PlaybackController player
    required property url artwork
    signal expandRequested()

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
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.maximumWidth: 576
            Layout.alignment: Qt.AlignCenter
            spacing: 0

            Row {
                Layout.alignment: Qt.AlignHCenter
                spacing: Theme.md
                IconButton { anchors.verticalCenter: parent.verticalCenter; label: qsTr("Previous"); icon.name: "skip_previous"; onClicked: root.player.previous() }
                IconButton {
                    primary: true
                    label: root.player.playing ? qsTr("Pause") : qsTr("Play")
                    icon.name: root.player.playing ? "pause" : "play_arrow"
                    onClicked: root.player.togglePlay()
                }
                IconButton { anchors.verticalCenter: parent.verticalCenter; label: qsTr("Next"); icon.name: "skip_next"; enabled: root.player.hasNext; onClicked: root.player.next() }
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
            VolumeControl { anchors.verticalCenter: parent.verticalCenter; player: root.player }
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
