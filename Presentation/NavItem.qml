import QtQuick
import QtQuick.Templates as T

// One entry in the sidebar. Disabled entries belong to pages not built yet.
T.AbstractButton {
    id: root
    focusPolicy: Qt.TabFocus

    property bool current: false
    property bool compact: false

    width: parent ? parent.width : implicitWidth
    implicitHeight: compact ? 28 : 40
    opacity: enabled ? 1 : 0.4
    Accessible.name: text
    HoverHandler { cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }

    background: Rectangle {
        radius: Theme.radius
        color: root.current ? Theme.selected : root.hovered ? Theme.surface : "transparent"
        border.width: root.visualFocus ? 1 : 0
        border.color: Theme.accent
        Behavior on color { ColorAnimation { duration: Theme.stateChange } }
    }
    contentItem: Item {
        Row {
            x: Theme.md
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.sm
            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: root.icon.name
                size: root.compact ? 14 : 18
                filled: root.current
                color: label.color
            }
            Text {
                id: label
                anchors.verticalCenter: parent.verticalCenter
                text: root.text
                font.family: Theme.body
                font.pixelSize: 14
                font.weight: root.compact ? Font.Normal : Font.Medium
                color: root.current ? Theme.textOnSelected : root.hovered ? Theme.text : Theme.textMuted
            }
        }
    }
}
