import QtQuick
import QtQuick.Controls.Basic

// A name and its value above a slider.
Column {
    id: root
    property string text
    property string shown
    property real current
    property alias from: slider.from
    property alias to: slider.to
    property alias stepSize: slider.stepSize
    signal moved(real value)
    width: parent?.width ?? 0
    Item {
        width: parent.width
        height: name.height
        AppText { id: name; text: root.text }
        AppText { anchors { right: parent.right; baseline: name.baseline } muted: true; text: root.shown }
    }
    Slider {
        id: slider
        width: parent.width
        height: 40
        snapMode: Slider.SnapAlways
        palette { dark: Style.accent; midlight: Style.outline }
        Accessible.name: root.text
        onMoved: root.moved(value)
        Binding { target: slider; property: "value"; value: root.current; when: !slider.pressed }
    }
}
