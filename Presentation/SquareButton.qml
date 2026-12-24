import QtQuick
import QtQuick.Templates as T

// A small bordered button that shows only an icon.
T.AbstractButton {
    id: root
    focusPolicy: Qt.TabFocus

    required property string label // For screen readers.
    property bool danger: false
    property int iconSize: 16

    implicitWidth: 32
    implicitHeight: 32
    opacity: enabled ? 1 : 0.35
    Accessible.name: label
    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Rectangle {
        radius: Theme.radius
        color: root.danger ? Theme.dangerSurface : Theme.surfaceHigh
        border.width: Theme.borderWidth
        border.color: root.visualFocus || root.hovered ? (root.danger ? Theme.danger : Theme.accent)
                    : root.danger ? Theme.dangerOutline : Theme.outlineVariant
    }
    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: root.icon.name
            size: root.iconSize
            color: root.danger ? Theme.danger : Theme.text
        }
    }
}
