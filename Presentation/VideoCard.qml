import QtQuick
import QtQuick.Templates as T

// A video or series as a card with its picture.
T.AbstractButton {
    id: root
    focusPolicy: Qt.TabFocus

    required property string title
    property string subtitle
    property string badge         ///< In the corner of the picture.
    property real progress: 0     ///< From 0 to 1; 0 shows no bar.
    property bool finished: false
    property real ratio: 9 / 16   ///< Height of the picture per width.
    property alias artwork: picture.source
    property alias placeholder: picture.placeholder
    signal menuRequested(point position)

    padding: Theme.md
    implicitHeight: picture.height + labels.height + Theme.md + 2 * padding
    Accessible.name: [title, subtitle, badge, finished ? qsTr("Watched") : ""].filter(part => part !== "").join(", ")
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: point => root.menuRequested(root.mapToItem(null, point.position))
    }

    background: Rectangle {
        radius: Theme.radiusLarge
        color: Theme.surface
        border.width: Theme.borderWidth
        border.color: root.hovered || root.visualFocus ? Theme.accent : Theme.outlineVariant
        Behavior on border.color { ColorAnimation { duration: Theme.stateChange } }
    }
    contentItem: Item {
        CoverArt {
            id: picture
            width: parent.width
            height: Math.round(width * root.ratio)
            placeholder: "movie"
            Rectangle {
                visible: root.badge !== ""
                anchors { right: parent.right; top: parent.top; margins: Theme.sm }
                width: badgeText.width + 2 * Theme.sm
                height: 20
                radius: Math.min(4, Theme.radiusSmall)
                color: Qt.alpha(Theme.surface, 0.85)
                Text {
                    id: badgeText
                    anchors.centerIn: parent
                    text: root.badge
                    font { family: Theme.mono; pixelSize: 11 }
                    color: Theme.text
                }
            }
            Rectangle {
                visible: root.finished
                anchors { left: parent.left; top: parent.top; margins: Theme.sm }
                width: 24; height: 24
                radius: 12
                color: Qt.alpha(Theme.surface, 0.85)
                Icon { anchors.centerIn: parent; name: "check_circle"; size: 18; color: Theme.success }
            }
            ProgressLine {
                visible: root.progress > 0
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.sm }
                value: root.progress
            }
        }
        Column {
            id: labels
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            spacing: 2
            Text {
                width: parent.width
                text: root.title
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font { family: Theme.headline; pixelSize: 15; variableAxes: ({ "wght": 600 }) }
                color: Theme.text
            }
            Text {
                width: parent.width
                text: root.subtitle
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font { family: Theme.body; pixelSize: 12 }
                color: Theme.textMuted
            }
        }
    }
}
