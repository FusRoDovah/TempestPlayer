import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    required property PlaybackController player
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

            Rectangle {
                implicitWidth: 40; implicitHeight: 40
                radius: Theme.radius
                color: Theme.selected
                Icon {
                    anchors.centerIn: parent
                    name: root.player.hasVideo ? "movie" : "album"
                    color: Theme.accent
                }
            }
            Text {
                Layout.fillWidth: true
                text: root.player.title
                elide: Text.ElideRight
                font { family: Theme.headline; pixelSize: 15; variableAxes: ({ "wght": 600 }) }
                color: Theme.text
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
                // Previous and next arrive with the play queue.
                IconButton { anchors.verticalCenter: parent.verticalCenter; label: qsTr("Previous"); icon.name: "skip_previous"; enabled: false }
                IconButton {
                    primary: true
                    label: root.player.playing ? qsTr("Pause") : qsTr("Play")
                    icon.name: root.player.playing ? "pause" : "play_arrow"
                    onClicked: root.player.togglePlay()
                }
                IconButton { anchors.verticalCenter: parent.verticalCenter; label: qsTr("Next"); icon.name: "skip_next"; enabled: false }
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
