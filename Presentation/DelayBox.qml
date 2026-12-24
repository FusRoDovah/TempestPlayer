import QtQuick

// Moves a track in time. A click on the number sets it back to zero.
Rectangle {
    id: root

    required property string label
    required property int delay
    property int step: 50
    signal changed(int delay)

    implicitWidth: 132
    implicitHeight: 32
    radius: Theme.radius
    color: Theme.surfaceLowest
    border.width: Theme.borderWidth
    border.color: Theme.outlineVariant

    IconButton {
        anchors { left: parent.left; leftMargin: 2; verticalCenter: parent.verticalCenter }
        label: qsTr("%1: %2 ms earlier").arg(root.label).arg(root.step)
        icon.name: "remove"
        autoRepeat: true
        onClicked: root.changed(root.delay - root.step)
    }
    Text {
        anchors.centerIn: parent
        text: root.label + " " + (root.delay > 0 ? "+" : "") + root.delay + " ms"
        font { family: Theme.mono; pixelSize: 11 }
        color: root.delay === 0 ? Theme.text : Theme.accent
        TapHandler { onTapped: root.changed(0) }
    }
    IconButton {
        anchors { right: parent.right; rightMargin: 2; verticalCenter: parent.verticalCenter }
        label: qsTr("%1: %2 ms later").arg(root.label).arg(root.step)
        icon.name: "add"
        autoRepeat: true
        onClicked: root.changed(root.delay + root.step)
    }
}
