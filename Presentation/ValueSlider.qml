import QtQuick
import QtQuick.Templates as T

T.Slider {

    focusPolicy: Qt.TabFocus
    id: root

    property int thickness: 6

    implicitHeight: 20
    implicitWidth: 112
    HoverHandler { cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }

    background: Rectangle {
        y: (root.height - height) / 2
        width: root.width
        height: root.thickness
        radius: height / 2
        color: Theme.surfaceHigh
        Rectangle {
            width: root.visualPosition * parent.width
            height: parent.height
            radius: parent.radius
            color: Theme.accent
        }
    }
    handle: Rectangle {
        x: root.visualPosition * (root.width - width)
        y: (root.height - height) / 2
        width: 14; height: 14; radius: 7
        color: Theme.accent
        border { width: root.visualFocus ? 2 : 0; color: Theme.text }
        visible: root.enabled && (root.hovered || root.pressed || root.visualFocus)
    }
}
