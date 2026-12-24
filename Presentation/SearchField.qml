import QtQuick
import QtQuick.Templates as T

T.TextField {
    id: root

    property string iconName: "search"

    implicitHeight: 32
    leftPadding: 40
    rightPadding: clearButton.visible ? 32 : Theme.md
    verticalAlignment: TextInput.AlignVCenter
    font { family: Theme.body; pixelSize: 14 }
    color: Theme.text
    placeholderTextColor: Theme.outline
    selectionColor: Theme.selected
    selectedTextColor: Theme.textOnSelected
    selectByMouse: true
    Accessible.name: placeholderText
    Keys.onEscapePressed: {
        clear();
        focus = false;
    }
    onAccepted: focus = false

    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.width: Theme.borderWidth
        border.color: root.activeFocus ? Theme.accent : Theme.outlineVariant
    }
    Icon { x: 12; anchors.verticalCenter: parent.verticalCenter; name: root.iconName }
    Text {
        x: root.leftPadding
        width: root.width - root.leftPadding - root.rightPadding
        anchors.verticalCenter: parent.verticalCenter
        visible: root.length === 0 && root.preeditText === ""
        text: root.placeholderText
        elide: Text.ElideRight
        font: root.font
        color: root.placeholderTextColor
        Accessible.ignored: true
    }
    IconButton {
        id: clearButton
        anchors { right: parent.right; rightMargin: 2; verticalCenter: parent.verticalCenter }
        visible: root.length > 0
        label: qsTr("Clear")
        icon.name: "close"
        iconSize: 16
        onClicked: root.clear()
    }
}
