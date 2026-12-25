import QtQuick
import QtQuick.Controls.Basic

// A button a finger can hit. With only an icon it is round and has no frame.
AbstractButton {
    id: root
    property string symbol
    property bool primary: false
    property int symbolSize: 24
    readonly property bool iconOnly: text === ""

    implicitHeight: Style.touch
    implicitWidth: iconOnly ? Style.touch : row.implicitWidth + 2 * Style.gap
    opacity: enabled ? 1 : 0.4
    background: Rectangle {
        radius: root.iconOnly ? height / 2 : Style.radius
        color: root.primary ? Style.accent : root.pressed ? Style.surfaceHigh : root.iconOnly ? "transparent" : Style.surface
        border { width: root.iconOnly || root.primary ? 0 : 1; color: Style.outline }
    }
    contentItem: Item {
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 8
            Text {
                visible: root.symbol !== ""
                anchors.verticalCenter: parent.verticalCenter
                text: root.symbol
                font { family: Style.icons; pixelSize: root.symbolSize }
                color: root.primary ? Style.textOnAccent : Style.text
            }
            Text {
                visible: !root.iconOnly
                anchors.verticalCenter: parent.verticalCenter
                text: root.text
                font { family: Style.body; pixelSize: 16 }
                color: root.primary ? Style.textOnAccent : Style.text
            }
        }
    }
}
