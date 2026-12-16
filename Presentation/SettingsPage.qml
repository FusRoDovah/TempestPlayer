pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

Item {
    id: root

    required property LibraryController library
    required property PlaybackController player
    signal addFolderRequested()

    Flickable {
        anchors.fill: parent
        contentHeight: column.height + 2 * Theme.lg
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}

        Column {
            id: column
            x: Theme.lg; y: Theme.lg
            width: Math.min(parent.width - 2 * Theme.lg, 720)
            spacing: Theme.lg

            Text {
                text: qsTr("Settings")
                font { family: Theme.headline; pixelSize: 24; variableAxes: ({ "wght": 700 }); letterSpacing: -0.25 }
                color: Theme.text
            }

            Rectangle {
                width: parent.width
                height: card.implicitHeight + 2 * Theme.lg
                radius: Theme.radiusLarge
                color: Theme.surface
                border.color: Theme.outlineVariant

                ColumnLayout {
                    id: card
                    x: Theme.lg; y: Theme.lg
                    width: parent.width - 2 * Theme.lg
                    spacing: Theme.md

                    Text {
                        text: qsTr("Library & Watched Folders")
                        font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                        color: Theme.text
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.xs
                        Repeater {
                            model: root.library.folders
                            Rectangle {
                                id: folder
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: 40
                                radius: Theme.radius
                                color: Theme.surfaceLowest
                                border.color: Theme.outlineVariant
                                RowLayout {
                                    anchors { fill: parent; leftMargin: Theme.sm; rightMargin: Theme.xs }
                                    spacing: Theme.sm
                                    Text {
                                        Layout.fillWidth: true
                                        text: folder.modelData.path
                                        elide: Text.ElideMiddle
                                        font { family: Theme.mono; pixelSize: 12 }
                                        color: Theme.text
                                    }
                                    Text {
                                        text: folder.modelData.available ? qsTr("Watched") : qsTr("Not available")
                                        font { family: Theme.mono; pixelSize: 12 }
                                        color: folder.modelData.available ? Theme.success : Theme.warning
                                    }
                                    IconButton {
                                        label: qsTr("Remove %1 from the library").arg(folder.modelData.path)
                                        icon.name: "close"
                                        onClicked: root.library.removeFolder(folder.modelData.id)
                                    }
                                }
                            }
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: qsTr("New music in these folders appears by itself. Removing a folder here never deletes your files.")
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.textMuted
                    }
                    RowLayout {
                        spacing: Theme.sm
                        ActionButton {
                            large: true
                            text: qsTr("Add Library Folder")
                            icon.name: "create_new_folder"
                            onClicked: root.addFolderRequested()
                        }
                        ActionButton {
                            large: true
                            enabled: !root.library.scanning && root.library.folders.length > 0
                            text: root.library.scanning ? qsTr("Scanning...") : qsTr("Scan Now")
                            icon.name: "refresh"
                            onClicked: root.library.rescan()
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: text !== ""
                        wrapMode: Text.Wrap
                        text: {
                            if (root.library.scanning)
                                return root.library.scanTotal > 0
                                    ? qsTr("%1 of %2 files").arg(root.library.scanDone).arg(root.library.scanTotal) : "";
                            const lines = [];
                            if (root.library.trackTotal > 0)
                                lines.push(qsTr("%1 tracks in your library.").arg(root.library.trackTotal));
                            if (root.library.unreadableFiles > 0)
                                lines.push(qsTr("%1 files are damaged or could not be read.").arg(root.library.unreadableFiles));
                            return lines.join(" ");
                        }
                        font { family: Theme.mono; pixelSize: 11 }
                        color: Theme.textMuted
                    }
                }
            }

            Rectangle {
                width: parent.width
                height: playback.implicitHeight + 2 * Theme.lg
                radius: Theme.radiusLarge
                color: Theme.surface
                border.color: Theme.outlineVariant

                ColumnLayout {
                    id: playback
                    x: Theme.lg; y: Theme.lg
                    width: parent.width - 2 * Theme.lg
                    spacing: Theme.md

                    Text {
                        text: qsTr("Playback")
                        font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                        color: Theme.text
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.md
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Even out loudness (ReplayGain)")
                            elide: Text.ElideRight
                            font { family: Theme.body; pixelSize: 14 }
                            color: Theme.text
                        }
                        SelectBox {
                            implicitWidth: 224
                            textRole: "text"
                            valueRole: "value"
                            model: [
                                { text: qsTr("Off"), value: PlaybackController.LoudnessOff },
                                { text: qsTr("Every track alike"), value: PlaybackController.LoudnessTrack },
                                { text: qsTr("Every album alike"), value: PlaybackController.LoudnessAlbum }
                            ]
                            currentIndex: root.player.loudness
                            Accessible.name: qsTr("Even out loudness")
                            onActivated: root.player.loudness = currentValue
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: qsTr("Works for files that contain ReplayGain values. Per album, quiet tracks stay quieter than loud ones.")
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.textMuted
                    }
                }
            }
        }
    }
}
