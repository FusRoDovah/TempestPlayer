import QtQuick
import QtQuick.Templates as T

// A bordered button with an icon and text.
T.AbstractButton {
    id: root

    property bool highlighted: false

    implicitWidth: contentItem.implicitWidth + leftPadding + rightPadding
    implicitHeight: 28
    leftPadding: Theme.sm + 2
    rightPadding: Theme.sm + 2
    Accessible.name: text
    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Rectangle {
        radius: Theme.radius
        color: root.highlighted ? Theme.selected : Theme.surfaceHigh
        border.color: root.hovered || root.visualFocus ? Theme.accent
                    : root.highlighted ? Theme.selected : Theme.outlineVariant
        Behavior on border.color { ColorAnimation { duration: Theme.stateChange } }
    }
    contentItem: Row {
        spacing: Theme.xs + 2
        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: root.icon.name
            size: 16
            color: root.highlighted ? Theme.textOnSelected : Theme.accent
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            font.family: Theme.body
            font.weight: Font.Medium
            font.pixelSize: 12
            color: root.highlighted ? Theme.textOnSelected : Theme.text
        }
    }
}
