import QtQuick
import QtQuick.Templates as T

// An album, artist or genre in the library grid.
T.AbstractButton {
    focusPolicy: Qt.TabFocus
    id: root

    required property string title
    property string details
    property alias artwork: cover.source
    property alias placeholder: cover.placeholder
    property alias placeholderColor: cover.placeholderColor
    property bool current: false

    padding: Theme.md
    Accessible.name: title + ", " + details
    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Rectangle {
        radius: Theme.radiusLarge
        color: Theme.surface
        border.color: root.current || root.hovered || root.visualFocus ? Theme.accent : Theme.outlineVariant
        Behavior on border.color { ColorAnimation { duration: Theme.stateChange } }
    }
    contentItem: Item {
        CoverArt { id: cover; width: parent.width; height: width }
        Column {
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
                text: root.details
                elide: Text.ElideRight
                font { family: Theme.body; pixelSize: 12 }
                color: Theme.textMuted
            }
        }
    }
}
