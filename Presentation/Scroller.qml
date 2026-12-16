import QtQuick
import QtQuick.Templates as T

// A thin vertical scroll bar.
T.ScrollBar {
    id: root

    implicitWidth: 10
    padding: 2
    minimumSize: 0.06
    policy: T.ScrollBar.AsNeeded
    visible: size < 1
    contentItem: Rectangle {
        radius: width / 2
        color: root.pressed || root.hovered ? Theme.outline : Theme.outlineVariant
    }
}
