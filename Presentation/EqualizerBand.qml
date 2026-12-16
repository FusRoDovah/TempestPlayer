import QtQuick
import QtQuick.Templates as T

// One vertical slider of the equalizer. A double click sets it to zero.
Item {
    id: root

    required property int frequency
    required property real gain
    required property real limit
    signal moved(real gain)

    implicitWidth: 40
    implicitHeight: 176

    Text {
        anchors { top: parent.top; horizontalCenter: parent.horizontalCenter }
        text: (root.gain > 0 ? "+" : "") + root.gain.toFixed(1)
        font { family: Theme.mono; pixelSize: 11 }
        color: root.gain === 0 ? Theme.textMuted : Theme.accent
    }
    T.Slider {
        focusPolicy: Qt.TabFocus
        id: slider
        anchors { top: parent.top; bottom: parent.bottom; topMargin: 20; bottomMargin: 20; horizontalCenter: parent.horizontalCenter }
        width: 28
        orientation: Qt.Vertical
        from: -root.limit
        to: root.limit
        stepSize: 0.5
        snapMode: T.Slider.SnapAlways
        value: root.gain
        onMoved: root.moved(value)
        Accessible.name: qsTr("%1 Hz").arg(root.frequency)
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        TapHandler { onDoubleTapped: root.moved(0) }

        background: Rectangle {
            x: (slider.width - width) / 2
            width: 6
            height: slider.height
            radius: 3
            color: Theme.surfaceHigh
            Rectangle {
                readonly property real middle: slider.height / 2
                readonly property real knob: slider.handle.y + slider.handle.height / 2
                y: Math.min(middle, knob)
                width: parent.width
                height: Math.abs(middle - knob)
                color: Theme.accent
            }
        }
        handle: Rectangle {
            x: (slider.width - width) / 2
            y: slider.visualPosition * (slider.height - height)
            width: 14; height: 14; radius: 7
            color: Theme.accent
            border { width: slider.visualFocus ? 2 : 0; color: Theme.text }
        }
    }
    Text {
        anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter }
        text: root.frequency >= 1000 ? root.frequency / 1000 + "k" : root.frequency
        font { family: Theme.mono; pixelSize: 11 }
        color: Theme.textMuted
    }
}
