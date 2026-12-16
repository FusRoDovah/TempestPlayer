import QtQuick
import Prototype

Window {
    width: 1280
    height: 720
    visible: true
    title: "TempestPlayer video prototype"
    color: "black"

    VideoItem {
        objectName: "video"
        anchors.fill: parent
    }

    // Half transparent and always moving, to show that QML blends over video.
    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 64
        color: "#B0080F11"

        Text {
            anchors.centerIn: parent
            text: "QML overlay"
            color: "#00E5FF"
            font.pixelSize: 24
        }
        Rectangle {
            width: 40; height: 40; radius: 20
            y: 12
            color: "#C084FC"
            NumberAnimation on x {
                from: 0; to: 300; duration: 1500; loops: Animation.Infinite
            }
        }
    }
}
