import QtQuick
import QtQuick.Effects

// The magic circle and floating slime behind every page. With the Tempest theme they take its accent colour.
Item {
    id: root

    property bool animated: true
    opacity: 0.2
    clip: true

    Image {
        anchors { top: parent.top; right: parent.right; topMargin: -80; rightMargin: -80 }
        width: 420; height: 420
        source: "Images/magic-circle.svg"
        sourceSize: Qt.size(840, 840)
        layer.enabled: Theme.tempest
        layer.effect: MultiEffect { colorization: 1.0; colorizationColor: Theme.accent }
        RotationAnimator on rotation {
            from: 0; to: 360; duration: 20000
            loops: Animation.Infinite; running: root.animated
        }
    }
    Image {
        id: slime
        property real rise: 0
        anchors { right: parent.right; bottom: parent.bottom; rightMargin: 32; bottomMargin: 64 + rise }
        width: 256; height: 188
        source: "Images/slime.svg"
        sourceSize: Qt.size(512, 376)
        layer.enabled: Theme.tempest
        layer.effect: MultiEffect { colorization: 1.0; colorizationColor: Theme.accent }
        SequentialAnimation on rise {
            loops: Animation.Infinite; running: root.animated
            NumberAnimation { to: 8; duration: 1500; easing.type: Easing.InOutQuad }
            NumberAnimation { to: 0; duration: 1500; easing.type: Easing.InOutQuad }
        }
    }
}
