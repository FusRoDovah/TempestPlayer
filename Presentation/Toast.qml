import QtQuick

// A message that disappears by itself.
Rectangle {
    id: root

    function show(text: string): void {
        label.text = text;
        opacity = 1;
        timer.restart();
    }

    width: Math.min(label.implicitWidth, parent.width - 4 * Theme.lg) + 2 * Theme.md
    height: label.height + 2 * Theme.sm + 4
    radius: Theme.radius
    color: Theme.surfaceHigh
    border.width: Theme.borderWidth
    border.color: Theme.accent
    opacity: 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: Theme.surfaceEnter } }
    Timer { id: timer; interval: 3500; onTriggered: root.opacity = 0 }
    Text {
        id: label
        anchors.centerIn: parent
        width: Math.min(implicitWidth, root.parent.width - 4 * Theme.lg)
        wrapMode: Text.Wrap
        font { family: Theme.body; pixelSize: 13 }
        color: Theme.text
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }
}
