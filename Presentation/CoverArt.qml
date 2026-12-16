import QtQuick
import QtQuick.Effects

// A cover with rounded corners, or an icon while there is none.
Rectangle {
    id: root

    property url source
    property string placeholder: "album"
    property color placeholderColor: Theme.accent

    radius: Theme.radius
    color: Theme.surfaceLowest
    border.color: Theme.outlineVariant

    Icon {
        anchors.centerIn: parent
        visible: image.status !== Image.Ready
        name: root.placeholder
        size: Math.min(48, root.width * 0.6)
        color: root.placeholderColor
    }
    Image {
        id: image
        anchors { fill: parent; margins: 1 }
        visible: false
        source: root.source
        sourceSize.width: Math.ceil(width * Screen.devicePixelRatio / 100) * 100
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
    }
    Rectangle {
        id: mask
        anchors.fill: image
        visible: false
        layer.enabled: true
        radius: root.radius - 1
    }
    MultiEffect {
        anchors.fill: image
        visible: image.status === Image.Ready
        source: image
        maskEnabled: true
        maskSource: mask
        maskThresholdMin: 0.5
        maskSpreadAtMin: 1
    }
}
