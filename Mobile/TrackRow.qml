import QtQuick
import QtQuick.Controls.Basic

// One track of a list. Holding it, or the button at its end, offers more.
AbstractButton {
    id: root
    property string title
    property string details
    property url cover
    property bool current: false
    property bool hasCover: true
    property string symbol: "more_vert"
    property string symbolName: qsTr("More")
    signal more()
    implicitHeight: 60
    Accessible.name: title
    onPressAndHold: more()
    background: Rectangle { radius: Style.radius; color: root.pressed ? Style.surfaceHigh : "transparent" }
    contentItem: Item {
        Rectangle {
            id: picture
            anchors.verticalCenter: parent.verticalCenter
            visible: root.hasCover
            width: visible ? 48 : 0; height: 48; radius: 6
            color: Style.surface
            Text { anchors.centerIn: parent; visible: image.status !== Image.Ready; text: "music_note"; font { family: Style.icons; pixelSize: 24 } color: Style.outline }
            Image { id: image; anchors.fill: parent; source: root.cover; sourceSize: Qt.size(144, 144); fillMode: Image.PreserveAspectCrop; asynchronous: true }
        }
        Column {
            anchors { left: picture.right; leftMargin: root.hasCover ? Style.gap : 4; right: button.left; verticalCenter: parent.verticalCenter }
            AppText { width: parent.width; text: root.title; wrapMode: Text.NoWrap; elide: Text.ElideRight; color: root.current ? Style.accent : Style.text }
            AppText { width: parent.width; visible: text !== ""; text: root.details; muted: true; wrapMode: Text.NoWrap; elide: Text.ElideRight; font.pixelSize: 13 }
        }
        BigButton { id: button; anchors { right: parent.right; verticalCenter: parent.verticalCenter } symbol: root.symbol; Accessible.name: root.symbolName; onClicked: root.more() }
    }
}
