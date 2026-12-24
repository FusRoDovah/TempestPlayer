import QtQuick
import QtQuick.Templates as T

T.AbstractButton {
    id: root
    focusPolicy: Qt.TabFocus

    width: parent ? parent.width : implicitWidth
    implicitHeight: 32
    Accessible.name: text
    Accessible.role: Accessible.MenuItem
    background: Rectangle { radius: Theme.radiusSmall; color: root.hovered || root.visualFocus ? Theme.selected : "transparent" }
    contentItem: Item {
        Icon { x: Theme.sm; anchors.verticalCenter: parent.verticalCenter; name: root.icon.name; size: 16; color: Theme.accent }
        Text {
            x: 36
            width: parent.width - x - Theme.sm
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            elide: Text.ElideRight
            font { family: Theme.body; pixelSize: 13 }
            color: Theme.text
        }
    }
}
