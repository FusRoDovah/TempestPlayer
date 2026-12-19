import QtQuick
import QtQuick.Templates as T

// An on/off switch with its label on the left.
T.Switch {
    id: root
    focusPolicy: Qt.TabFocus

    implicitHeight: 32
    implicitWidth: 320
    Accessible.name: text
    HoverHandler { cursorShape: Qt.PointingHandCursor }

    indicator: Rectangle {
        x: root.width - width
        anchors.verticalCenter: parent.verticalCenter
        width: 40; height: 22; radius: 11
        color: root.checked ? Theme.accent : Theme.surfaceHigh
        border.color: root.visualFocus || root.hovered ? Theme.accent : Theme.outlineVariant
        Rectangle {
            x: root.checked ? parent.width - width - 3 : 3
            anchors.verticalCenter: parent.verticalCenter
            width: 16; height: 16; radius: 8
            color: root.checked ? Theme.textOnAccent : Theme.textMuted
            Behavior on x { NumberAnimation { duration: Theme.stateChange } }
        }
    }
    contentItem: Text {
        rightPadding: 56
        text: root.text
        textFormat: Text.PlainText
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
        font { family: Theme.body; pixelSize: 14 }
        color: root.enabled ? Theme.text : Theme.textMuted
    }
}
