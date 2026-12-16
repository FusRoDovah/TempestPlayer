import QtQuick

// Follows playback, except while dragged; seeks when the handle is released.
ValueSlider {
    id: root

    required property PlaybackController player
    /// The time to show next to the bar: the target while dragging.
    readonly property real shownPosition: pressed ? value : player.position

    from: 0
    to: Math.max(1, player.duration)
    stepSize: 1
    enabled: player.duration > 0
    Accessible.name: qsTr("Position")

    onPressedChanged: if (!pressed) player.seek(Math.round(value))
    Keys.onLeftPressed: player.seekBy(-5000)
    Keys.onRightPressed: player.seekBy(5000)

    Binding on value {
        when: !root.pressed
        value: root.player.position
    }
}
