import QtQuick
import QtQuick.Controls.Basic

// A title as its cover, with the name below. Holding it can offer more.
AbstractButton {
    id: root
    property string title
    property string details
    property string cover
    property real ratio: 1.5 ///< Height by width.
    property string symbol: "movie" ///< Without a cover.
    implicitHeight: picture.height + 46
    opacity: enabled ? 1 : 0.5
    Accessible.name: title
    contentItem: Item {
        Rectangle {
            id: picture
            width: parent.width
            height: width * root.ratio
            radius: Style.radius
            color: Style.surface
            Text {
                anchors.centerIn: parent
                visible: image.status !== Image.Ready
                text: root.symbol
                font { family: Style.icons; pixelSize: 36 }
                color: Style.outline
            }
            Image {
                id: image
                anchors.fill: parent
                source: root.cover
                sourceSize: Qt.size(300, 300 * root.ratio)
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                // There may have been no connection. Tries again when it is shown again.
                function retry(): void {
                    if (status !== Image.Error || !visible)
                        return;
                    source = "";
                    source = Qt.binding(() => root.cover);
                }
                onVisibleChanged: retry()
                Connections { target: Qt.application; function onStateChanged() { if (Qt.application.state === Qt.ApplicationActive) image.retry(); } }
            }
            Rectangle { anchors.fill: parent; color: Style.accent; opacity: root.pressed ? 0.2 : 0 }
        }
        Column {
            anchors { top: picture.bottom; topMargin: 5; left: parent.left; right: parent.right }
            AppText { width: parent.width; text: root.title; wrapMode: Text.NoWrap; elide: Text.ElideRight; font.pixelSize: 14 }
            AppText { width: parent.width; text: root.details; muted: true; wrapMode: Text.NoWrap; elide: Text.ElideRight; font.pixelSize: 12 }
        }
    }
}
