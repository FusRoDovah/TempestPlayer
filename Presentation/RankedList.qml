pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// A titled top list, such as the songs played most.
Rectangle {
    id: root

    property alias title: heading.text
    /// Objects with a title, a subtitle, an artwork address and a value.
    required property var items
    property string placeholder: "music_note"
    property string emptyText: qsTr("Nothing yet")
    property bool clickable: false
    signal activated(int row)

    implicitHeight: body.height + 2 * Theme.md
    radius: Theme.radiusLarge
    color: Theme.surface
    border.color: Theme.outlineVariant

    Column {
        id: body
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.md }
        spacing: Theme.xs
        Text {
            id: heading
            bottomPadding: Theme.sm
            font { family: Theme.headline; pixelSize: 16; variableAxes: ({ "wght": 600 }) }
            color: Theme.text
        }
        Text {
            visible: root.items.length === 0
            text: root.emptyText
            font { family: Theme.body; pixelSize: 13 }
            color: Theme.textMuted
        }
        Repeater {
            model: root.items
            T.AbstractButton {
                id: row
                required property int index
                required property var modelData
                width: body.width
                implicitHeight: 48
                enabled: root.clickable
                focusPolicy: Qt.TabFocus
                Accessible.name: (index + 1) + ". " + modelData.title + (modelData.value ? ", " + modelData.value : "")
                onClicked: root.activated(index)
                HoverHandler { enabled: root.clickable; cursorShape: Qt.PointingHandCursor }
                background: Rectangle {
                    radius: Theme.radius
                    color: row.hovered && root.clickable ? Theme.surfaceHigh : "transparent"
                    border.width: row.visualFocus ? 1 : 0
                    border.color: Theme.accent
                }
                contentItem: RowLayout {
                    spacing: Theme.sm
                    Text {
                        Layout.preferredWidth: 24
                        horizontalAlignment: Text.AlignRight
                        text: row.index + 1
                        font { family: Theme.mono; pixelSize: 11 }
                        color: Theme.textMuted
                    }
                    CoverArt {
                        implicitWidth: 36; implicitHeight: 36
                        source: row.modelData.artwork
                        placeholder: root.placeholder
                    }
                    Column {
                        Layout.fillWidth: true
                        Text {
                            width: parent.width
                            text: row.modelData.title
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            font { family: Theme.body; pixelSize: 14; weight: Font.Medium }
                            color: Theme.text
                        }
                        Text {
                            width: parent.width
                            visible: text !== ""
                            text: row.modelData.subtitle
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            font { family: Theme.body; pixelSize: 12 }
                            color: Theme.textMuted
                        }
                    }
                    Text {
                        rightPadding: Theme.sm
                        text: row.modelData.value
                        font { family: Theme.mono; pixelSize: 11 }
                        color: Theme.textMuted
                    }
                }
            }
        }
    }
}
