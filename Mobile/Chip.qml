import QtQuick
import QtQuick.Controls.Basic

// One of a few choices in a row.
AbstractButton {
    id: root
    property bool chosen: false
    height: 40
    width: label.implicitWidth + 28
    Accessible.checked: chosen
    background: Rectangle { radius: 20; color: root.chosen ? Style.accent : Style.surface }
    contentItem: Item { AppText { id: label; anchors.centerIn: parent; text: root.text; color: root.chosen ? Style.textOnAccent : Style.text } }
}
