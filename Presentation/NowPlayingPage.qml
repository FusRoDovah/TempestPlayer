pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects
import QtQuick.Layouts
import QtQuick.Templates as T

// The current track in large, with every control and what comes next.
Item {
    id: root

    required property PlaybackController player
    required property ChapterController chapters
    required property PlaylistController playlists
    required property LyricsController lyrics
    required property url artwork
    readonly property bool isFavorite: playlists.favoritesRevision >= 0 && playlists.isFavorite(player.trackId)
    readonly property bool hasSidePanel: width >= 900
    property bool showsLyrics: false
    signal backRequested()
    signal queueRequested()
    signal menuRequested(var trackIds, point position)

    Binding { target: root.lyrics; property: "watching"; value: root.visible && root.hasSidePanel && root.showsLyrics }

    PageHeader {
        id: header
        width: parent.width
        title: qsTr("Now Playing")
        canGoBack: true
        onBackRequested: root.backRequested()
        ActionButton {
            large: true
            text: qsTr("Open Queue")
            icon.name: "queue_music"
            onClicked: root.queueRequested()
        }
    }

    RowLayout {
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom; margins: Theme.lg }
        spacing: Theme.xl

        ColumnLayout {
            id: main
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 7
            Layout.alignment: Qt.AlignHCenter
            Layout.maximumWidth: 720
            spacing: Theme.lg

            // As large as the other rows leave room for.
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.maximumHeight: 448
                CoverArt {
                    anchors.centerIn: parent
                    width: Math.min(parent.width, parent.height)
                    height: width
                    radius: Theme.radiusLarge
                    color: Theme.surface
                    border.width: Theme.borderWidth
                    border.color: Theme.accent
                    source: root.artwork
                    placeholder: ""
                    Image {
                        anchors.centerIn: parent
                        visible: root.artwork.toString() === ""
                        width: parent.width * 0.4; height: width
                        sourceSize: Qt.size(360, 360)
                        fillMode: Image.PreserveAspectFit
                        source: "Images/slime.svg"
                        layer.enabled: Theme.tempest
                        layer.effect: MultiEffect { colorization: 1.0; colorizationColor: Theme.accent }
                    }
                }
            }
            Text {
                Layout.fillWidth: true
                Layout.topMargin: -Theme.sm
                visible: text !== ""
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: {
                    const gain = root.player.gain;
                    const parts = [root.player.quality];
                    if (gain !== undefined)
                        parts.push(qsTr("ReplayGain %1 dB").arg((gain > 0 ? "+" : "") + gain.toFixed(1)));
                    return parts.filter(part => part !== "").join(" · ");
                }
                font { family: Theme.mono; pixelSize: 11 }
                color: Theme.accent
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.md
                Column {
                    Layout.fillWidth: true
                    Text {
                        width: parent.width
                        text: root.player.title
                        elide: Text.ElideRight
                        font { family: Theme.headline; pixelSize: 24; variableAxes: ({ "wght": 700 }); letterSpacing: -0.25 }
                        color: Theme.text
                    }
                    ArtistText {
                        width: parent.width
                        visible: plain !== ""
                        plain: [root.player.artist, root.player.album].filter(part => part !== "").join(" · ")
                        artists: root.player.artists
                        restCursor: Qt.ArrowCursor
                        font.pixelSize: 14
                    }
                }
                ActionButton {
                    visible: root.player.trackId !== ""
                    large: true
                    active: root.isFavorite
                    text: root.isFavorite ? qsTr("Favorited") : qsTr("Favorite")
                    icon.name: "favorite"
                    onClicked: root.playlists.setFavorite(root.player.trackId, !root.isFavorite)
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                SeekBar {
                    id: seekBar
                    Layout.fillWidth: true
                    thickness: 8
                    player: root.player
                    chapters: root.chapters.chapters
                }
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: Theme.formatTime(seekBar.shownPosition) + (seekBar.shownChapter !== "" ? "  ·  " + seekBar.shownChapter : "")
                        font { family: Theme.mono; pixelSize: 11 }
                        color: Theme.text
                    }
                    Text {
                        text: Theme.formatTime(root.player.duration)
                        font { family: Theme.mono; pixelSize: 11 }
                        color: Theme.textMuted
                    }
                }
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 80
                radius: Theme.radius
                color: Theme.surface
                border.width: Theme.borderWidth
                border.color: Theme.outlineVariant

                Row {
                    anchors { left: parent.left; leftMargin: Theme.md; verticalCenter: parent.verticalCenter }
                    spacing: Theme.xs
                    ShuffleButton { anchors.verticalCenter: parent.verticalCenter; implicitWidth: 36; iconSize: 22; player: root.player }
                    RepeatButton { anchors.verticalCenter: parent.verticalCenter; implicitWidth: 36; iconSize: 22; player: root.player }
                    SpeedBox { anchors.verticalCenter: parent.verticalCenter; player: root.player }
                }
                Row {
                    anchors.centerIn: parent
                    spacing: Theme.sm
                    SquareButton {
                        anchors.verticalCenter: parent.verticalCenter
                        implicitWidth: 40; implicitHeight: 40; iconSize: 22
                        label: qsTr("Previous")
                        icon.name: "skip_previous"
                        onClicked: root.player.previous()
                    }
                    IconButton {
                        primary: true
                        implicitWidth: 48; iconSize: 28
                        label: root.player.playing ? qsTr("Pause") : qsTr("Play")
                        icon.name: root.player.playing ? "pause" : "play_arrow"
                        onClicked: root.player.togglePlay()
                    }
                    SquareButton {
                        anchors.verticalCenter: parent.verticalCenter
                        implicitWidth: 40; implicitHeight: 40; iconSize: 22
                        label: qsTr("Next")
                        icon.name: "skip_next"
                        enabled: root.player.hasNext
                        onClicked: root.player.next()
                    }
                }
                VolumeControl {
                    anchors { right: parent.right; rightMargin: Theme.md; verticalCenter: parent.verticalCenter }
                    player: root.player
                    showPercent: true
                    sliderWidth: 88
                }
            }
        }

        Rectangle {
            visible: root.hasSidePanel
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 5
            radius: Theme.radius
            color: Theme.surface
            border.width: Theme.borderWidth
            border.color: Theme.outlineVariant

            RowLayout {
                id: queueTitle
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.lg }
                spacing: Theme.sm
                TabStrip {
                    options: [{ value: false, text: qsTr("Up Next") }, { value: true, text: qsTr("Lyrics") }]
                    current: root.showsLyrics
                    onSelected: value => root.showsLyrics = value
                }
                Item { Layout.fillWidth: true }
                Text {
                    visible: root.showsLyrics && root.lyrics.found
                    text: "lrclib.net"
                    font { family: Theme.mono; pixelSize: 11 }
                    color: Theme.textMuted
                }
                ActionButton {
                    visible: root.showsLyrics && root.lyrics.hasReadings
                    active: root.lyrics.showReadings
                    text: qsTr("Latin letters")
                    onClicked: root.lyrics.showReadings = !root.lyrics.showReadings
                }
                Text {
                    visible: !root.showsLyrics && root.player.queue.count > 0
                    text: qsTr("%1 of %2").arg(root.player.queue.currentIndex + 1).arg(root.player.queue.count)
                    font { family: Theme.mono; pixelSize: 11 }
                    color: Theme.textMuted
                }
            }
            Rectangle {
                id: line
                anchors { left: queueTitle.left; right: queueTitle.right; top: queueTitle.bottom; topMargin: Theme.sm }
                height: 1
                color: Theme.outlineVariant
            }
            LyricsView {
                objectName: "lyricsView"
                anchors { left: parent.left; right: parent.right; top: line.bottom; bottom: parent.bottom; margins: Theme.lg; topMargin: Theme.sm; rightMargin: Theme.md }
                visible: root.showsLyrics
                lyrics: root.lyrics
                hasSong: root.player.hasMedia
            }
            ListView {
                id: list
                visible: !root.showsLyrics
                anchors { left: parent.left; right: parent.right; top: line.bottom; bottom: parent.bottom; margins: Theme.md; topMargin: Theme.sm }
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: root.player.queue
                T.ScrollBar.vertical: Scroller {}
                delegate: TrackRow {
                    width: list.width - Theme.md
                    trackNumber: 0 // Shows the place in the queue instead.
                    current: index === root.player.queue.currentIndex
                    onClicked: root.player.playQueueRow(index)
                    onMenuRequested: position => root.menuRequested([trackId], position)
                }
                function showCurrent(): void {
                    if (visible)
                        positionViewAtIndex(Math.max(0, root.player.queue.currentIndex), ListView.Beginning);
                }
                onVisibleChanged: showCurrent()
                Connections {
                    target: root.player.queue
                    function onCurrentIndexChanged() { list.showCurrent(); }
                }
            }
            Text {
                anchors.centerIn: parent
                visible: !root.showsLyrics && root.player.queue.count === 0
                width: parent.width - 2 * Theme.lg
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: qsTr("Nothing is queued after this.")
                font { family: Theme.body; pixelSize: 14 }
                color: Theme.textMuted
            }
        }
    }
}
