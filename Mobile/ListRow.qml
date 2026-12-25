import QtQuick
import QtQuick.Controls.Basic

// A line of a list: a title with details below it, and room for buttons.
AbstractButton {
    id: root
    property string title
    property string details
    property bool chosen: false
    property color fill: Style.surface
    property color detailsColor: Style.textMuted
    default property alias extra: buttons.data

    implicitHeight: Math.max(56, texts.implicitHeight + 20)
    Accessible.name: title
    background: Rectangle { radius: Style.radius; color: root.pressed ? Style.outline : root.fill; border { width: root.chosen ? 1 : 0; color: Style.accent } }
    contentItem: Item {
        Column {
            id: texts
            anchors { left: parent.left; right: buttons.left; margins: Style.gap; verticalCenter: parent.verticalCenter }
            spacing: 2
            AppText { width: parent.width; text: root.title; maximumLineCount: 4; elide: Text.ElideRight }
            AppText { width: parent.width; visible: text !== ""; text: root.details; muted: true; color: root.detailsColor; maximumLineCount: 2; elide: Text.ElideRight; font.pixelSize: 13 }
        }
        Row { id: buttons; anchors { right: parent.right; verticalCenter: parent.verticalCenter } }
    }
}
