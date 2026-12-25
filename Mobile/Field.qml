import QtQuick
import QtQuick.Controls.Basic

// A line to type in.
TextField {
    id: root
    implicitHeight: Style.touch
    leftPadding: Style.gap
    rightPadding: Style.gap
    placeholderTextColor: Style.textMuted
    // Without this, a word can still be unconfirmed when Enter is pressed.
    inputMethodHints: Qt.ImhNoPredictiveText
    // Otherwise Enter goes to the next field instead of accepting this one.
    EnterKey.type: Qt.EnterKeyDone
    font { family: Style.body; pixelSize: 16 }
    color: Style.text
    background: Rectangle { radius: Style.radius; color: Style.surface; border.color: root.activeFocus ? Style.accent : Style.outline }
}
