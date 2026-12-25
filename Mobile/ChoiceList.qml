pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// Choices as {text, value}, one of them (or with "several", some) ticked.
Column {
    id: root
    property var options: []
    property var current
    property bool several: false
    signal selected(var value)
    width: parent?.width ?? 0
    Repeater {
        model: root.options
        AbstractButton {
            id: choice
            required property var modelData
            readonly property bool chosen: root.several ? (root.current ?? []).includes(modelData.value) : root.current === modelData.value
            width: root.width
            height: Math.max(Style.touch, label.implicitHeight + 16)
            Accessible.name: modelData.text
            Accessible.checked: chosen
            background: Rectangle { radius: Style.radius; color: choice.pressed ? Style.surfaceHigh : "transparent" }
            contentItem: Item {
                Text {
                    id: tick
                    x: 4
                    anchors.verticalCenter: parent.verticalCenter
                    width: 24
                    text: choice.chosen ? "check" : ""
                    font { family: Style.icons; pixelSize: 22 }
                    color: Style.accent
                }
                AppText {
                    id: label
                    anchors { left: tick.right; leftMargin: 8; right: parent.right; verticalCenter: parent.verticalCenter }
                    text: choice.modelData.text
                    color: choice.chosen ? Style.accent : Style.text
                }
            }
            onClicked: root.selected(modelData.value)
        }
    }
}
