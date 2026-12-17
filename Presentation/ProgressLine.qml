import QtQuick

// A thin bar that shows how far a video was watched.
Rectangle {
    id: root

    required property real value ///< From 0 to 1.

    implicitHeight: 6
    radius: height / 2
    color: Theme.surfaceHigh
    Rectangle {
        width: Math.max(parent.height, Math.min(1, root.value) * parent.width)
        height: parent.height
        radius: parent.radius
        color: Theme.accent
    }
}
