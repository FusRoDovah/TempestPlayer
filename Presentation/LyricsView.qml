pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

// The lyrics of the current song. Timed ones follow the music.
Item {
    id: root

    required property LyricsController lyrics
    required property bool hasSong
    readonly property var families: ({ "ja": "Yu Gothic UI", "ko": "Malgun Gothic", "zh": "Microsoft YaHei UI" })

    function showCurrent(): void {
        if (visible && !pause.running && lyrics.current >= 0)
            list.positionCurrent();
    }
    onVisibleChanged: showCurrent()

    Timer { id: pause; interval: 4000; onTriggered: root.showCurrent() }
    Connections {
        target: root.lyrics
        function onCurrentChanged() { root.showCurrent(); }
        function onLinesChanged() {
            pause.stop();
            list.contentY = list.originY;
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        clip: true
        visible: root.lyrics.state === LyricsController.Ready
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller { id: scroller }
        model: root.lyrics.lines
        currentIndex: -1
        // All of them, because their heights decide where the current one is.
        cacheBuffer: 100000
        onMovingChanged: if (moving) { glide.stop(); pause.restart(); }

        function positionCurrent(): void {
            const from = contentY;
            glide.stop();
            positionViewAtIndex(root.lyrics.current, ListView.Center);
            const to = contentY;
            contentY = from;
            glide.to = to;
            glide.start();
        }
        NumberAnimation { id: glide; target: list; property: "contentY"; duration: Theme.surfaceEnter; easing.type: Easing.OutCubic }
        Connections {
            target: scroller
            function onPressedChanged() { glide.stop(); pause.restart(); }
        }

        delegate: T.AbstractButton {
            id: line
            required property int index
            required property var modelData
            readonly property bool isCurrent: index === root.lyrics.current
            readonly property color tint: !root.lyrics.timed ? Theme.text : isCurrent ? Theme.accent : hovered ? Theme.text : Theme.textMuted
            width: list.width - Theme.md
            implicitHeight: column.height + 2 * Theme.sm
            enabled: root.lyrics.timed
            Accessible.name: modelData.text
            onClicked: {
                pause.stop();
                root.lyrics.play(index);
            }
            HoverHandler { enabled: root.lyrics.timed; cursorShape: Qt.PointingHandCursor }

            contentItem: Item {
                Column {
                    id: column
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    spacing: 2
                    Text {
                        width: parent.width
                        text: line.modelData.text !== "" ? line.modelData.text : root.lyrics.timed ? "♪" : " "
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font { family: root.families[root.lyrics.language] ?? Theme.body; pixelSize: 18; weight: Font.Medium }
                        color: line.tint
                        Behavior on color { ColorAnimation { duration: Theme.stateChange } }
                    }
                    Text {
                        width: parent.width
                        visible: root.lyrics.showReadings && text !== ""
                        text: line.modelData.reading
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font { family: Theme.body; pixelSize: 14 }
                        color: line.tint
                        opacity: 0.8
                    }
                }
            }
        }
    }

    Column {
        anchors.centerIn: parent
        width: parent.width - 2 * Theme.lg
        visible: !list.visible
        spacing: Theme.md
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: {
                if (!root.hasSong)
                    return qsTr("Nothing is playing.");
                switch (root.lyrics.state) {
                case LyricsController.Missing:
                    return root.lyrics.online ? qsTr("No lyrics found for this song.")
                        : qsTr("This song has no lyrics of its own. TempestPlayer can look them up at lrclib.net. For that it sends the names of the artist, album and song, and the song's length.");
                case LyricsController.Failed: return qsTr("The lyrics could not be loaded from lrclib.net.");
                default: return qsTr("Looking for lyrics...");
                }
            }
            font { family: Theme.body; pixelSize: 14 }
            color: Theme.textMuted
        }
        ActionButton {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: root.hasSong && root.lyrics.state === LyricsController.Missing && !root.lyrics.online
            large: true
            text: qsTr("Look Up Lyrics Online")
            icon.name: "search"
            onClicked: root.lyrics.online = true
        }
        ActionButton {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: root.hasSong && root.lyrics.state === LyricsController.Failed
            large: true
            text: qsTr("Try Again")
            icon.name: "refresh"
            onClicked: root.lyrics.retry()
        }
    }
}
