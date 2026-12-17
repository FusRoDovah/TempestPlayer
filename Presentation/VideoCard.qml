import QtQuick
import QtQuick.Templates as T

// A started video on the home page.
T.AbstractButton {
    id: root
    focusPolicy: Qt.TabFocus

    required property string title
    required property string folderName
    required property string details
    required property real durationMs
    required property real positionMs
    property alias artwork: picture.source

    padding: Theme.md
    implicitHeight: picture.height + labels.height + Theme.md + 2 * padding
    Accessible.name: qsTr("Resume %1").arg(title)
    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Rectangle {
        radius: Theme.radiusLarge
        color: Theme.surface
        border.color: root.hovered || root.visualFocus ? Theme.accent : Theme.outlineVariant
        Behavior on border.color { ColorAnimation { duration: Theme.stateChange } }
    }
    contentItem: Item {
        CoverArt {
            id: picture
            width: parent.width
            height: Math.round(width * 9 / 16)
            placeholder: "movie"
            Rectangle {
                anchors { right: parent.right; top: parent.top; margins: Theme.sm }
                width: time.width + 2 * Theme.sm
                height: 20
                radius: 4
                color: "#D9192122"
                Text {
                    id: time
                    anchors.centerIn: parent
                    text: Theme.formatTime(root.positionMs) + " / " + Theme.formatTime(root.durationMs)
                    font { family: Theme.mono; pixelSize: 11 }
                    color: Theme.text
                }
            }
            ProgressLine {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.sm }
                value: root.positionMs / Math.max(1, root.durationMs)
            }
        }
        Column {
            id: labels
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            spacing: 2
            Text {
                width: parent.width
                text: root.title
                elide: Text.ElideRight
                font { family: Theme.headline; pixelSize: 15; variableAxes: ({ "wght": 600 }) }
                color: Theme.text
            }
            Text {
                width: parent.width
                text: [root.folderName, root.details].filter(part => part !== "").join(" · ")
                elide: Text.ElideRight
                font { family: Theme.body; pixelSize: 12 }
                color: Theme.textMuted
            }
        }
    }
}
