import QtQuick
import QtQuick.Templates as T

// A round or plain button that shows only an icon.
T.AbstractButton {
    focusPolicy: Qt.TabFocus
    id: root

    required property string label // For tooltips and screen readers.
    property bool primary: false
    property int iconSize: 18
    property bool active: false ///< Switched on.

    implicitWidth: primary ? 36 : 28
    implicitHeight: implicitWidth
    opacity: enabled ? 1 : 0.35
    Accessible.name: label
    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Rectangle {
        radius: width / 2
        color: root.primary ? Theme.accent : "transparent"
        border.width: root.visualFocus ? 2 : 0
        border.color: root.primary ? Theme.text : Theme.accent
    }
    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: root.icon.name
            size: root.iconSize
            filled: root.primary || root.active
            color: root.primary ? Theme.textOnAccent : root.active ? Theme.accent : root.hovered ? Theme.text : Theme.textMuted
        }
    }
}
