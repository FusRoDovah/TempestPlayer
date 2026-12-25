import QtQuick
import QtQuick.Controls.Basic

// A line with a switch at its end.
AbstractButton {
    id: root
    property string details
    checkable: true
    implicitHeight: Math.max(56, texts.implicitHeight + 16)
    contentItem: Item {
        Column {
            id: texts
            anchors { left: parent.left; right: track.left; rightMargin: Style.gap; verticalCenter: parent.verticalCenter }
            AppText { width: parent.width; text: root.text }
            AppText { width: parent.width; visible: text !== ""; muted: true; text: root.details }
        }
        Rectangle {
            id: track
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            width: 48; height: 28; radius: 14
            color: root.checked ? Style.accent : Style.surfaceHigh
            border { width: root.checked ? 0 : 1; color: Style.outline }
            Rectangle {
                x: root.checked ? parent.width - width - 4 : 4
                anchors.verticalCenter: parent.verticalCenter
                width: 20; height: 20; radius: 10
                color: root.checked ? Style.textOnAccent : Style.textMuted
                Behavior on x { NumberAnimation { duration: 120 } }
            }
        }
    }
}
