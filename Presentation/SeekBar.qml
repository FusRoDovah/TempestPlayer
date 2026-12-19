import QtQuick

// Follows playback, except while dragged; seeks when the handle is released.
ValueSlider {
    id: root

    required property PlaybackController player
    /// Objects with "text" and "startMs", as ChapterController gives them.
    property var chapters: []
    /// The chapter at the shown position, or an empty text.
    readonly property string shownChapter: {
        let title = "";
        for (const chapter of chapters) {
            if (chapter.startMs <= shownPosition)
                title = chapter.text;
        }
        return title;
    }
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

    // A gap in the bar where a chapter begins.
    Repeater {
        model: root.player.duration > 0 ? root.chapters.slice(1) : []
        Rectangle {
            required property var modelData
            x: modelData.startMs / root.player.duration * root.width - width / 2
            y: (root.height - root.thickness) / 2
            width: 2
            height: root.thickness
            color: Theme.background
        }
    }

    Binding on value {
        when: !root.pressed
        value: root.player.position
    }
}
