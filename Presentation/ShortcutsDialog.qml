pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// Explains the keyboard shortcuts.
Panel {
    id: root

    required property Shortcuts shortcuts

    title: qsTr("Keyboard Shortcuts")
    width: 760

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.xl
        Repeater {
            model: root.shortcuts.groups
            ColumnLayout {
                id: group
                required property var modelData
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
                spacing: Theme.xs
                Text {
                    text: group.modelData.title
                    font { family: Theme.body; pixelSize: 14; weight: Font.Medium }
                    color: Theme.accent
                }
                Repeater {
                    model: group.modelData.shortcuts.filter(shortcut => !shortcut.hidden)
                    RowLayout {
                        id: entry
                        required property var modelData
                        spacing: Theme.sm
                        Rectangle {
                            implicitWidth: 72
                            implicitHeight: 22
                            radius: Theme.radiusSmall
                            color: Theme.surfaceHigh
                            border.width: Theme.borderWidth
                            border.color: Theme.outlineVariant
                            Text {
                                anchors.centerIn: parent
                                text: entry.modelData.keys
                                font { family: Theme.mono; pixelSize: 11 }
                                color: Theme.text
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: entry.modelData.text
                            elide: Text.ElideRight
                            font { family: Theme.body; pixelSize: 13 }
                            color: Theme.textMuted
                        }
                    }
                }
            }
        }
    }
    ActionButton {
        Layout.alignment: Qt.AlignRight
        large: true
        text: qsTr("Close")
        onClicked: root.close()
    }
}
