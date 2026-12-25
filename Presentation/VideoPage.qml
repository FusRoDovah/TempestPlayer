import QtQuick
import QtQuick.Layouts

// The video with its controls. In fullscreen the controls float above the
// video and disappear when the mouse rests.
Item {
    id: root

    required property PlaybackController player
    required property TrackController tracks
    required property ChapterController chapters
    required property VideoController videos
    required property PictureController picture
    property bool fullscreen: false
    /// Set if the picture is a player from this website. It has controls of its
    /// own, and nothing may cover it.
    property url website
    readonly property bool embedded: website.toString() !== ""
    /// The video picture is placed inside this item.
    readonly property alias stage: stage

    signal backRequested()
    signal fullscreenRequested(bool fullscreen)
    signal subtitlesRequested()
    signal subtitleStyleRequested()

    readonly property bool controlsVisible: !fullscreen || embedded || !player.playing || awake.running || controlsHover.hovered
                                            || audioBox.popup.visible || subtitleBox.popup.visible
                                            || chapterBox.popup.visible || pictureMenu.visible
    readonly property real contentWidth: width - 2 * Theme.lg

    function wake() { awake.restart(); }
    /// Closes the picture menu. False if it was not open.
    function closeMenu(): bool {
        const wasOpen = pictureMenu.visible;
        pictureMenu.close();
        return wasOpen;
    }
    onFullscreenChanged: wake()
    Timer { id: awake; interval: 3000 }

    Rectangle {
        id: stage
        readonly property real freeHeight: controls.y - header.height - Theme.lg - Theme.md
        readonly property real topSpace: root.embedded ? header.height : 0 // In fullscreen.
        // All the room there is; mpv keeps the picture's shape inside it.
        width: root.fullscreen ? root.width : Math.max(0, root.contentWidth)
        height: root.fullscreen ? root.height - topSpace : Math.max(0, freeHeight)
        x: (root.width - width) / 2
        y: root.fullscreen ? topSpace : header.height + Theme.lg
        color: "black"
        border.width: root.fullscreen ? 0 : 1
        border.color: Theme.outlineVariant
    }

    // After a video: the next of its series or folder, after a short countdown.
    Rectangle {
        z: 2
        visible: root.videos.upNext !== ""
        anchors {
            right: stage.right
            bottom: stage.bottom
            margins: Theme.lg
            // In fullscreen, the controls are on the picture.
            bottomMargin: root.fullscreen && root.controlsVisible ? controls.height + 2 * Theme.lg : Theme.lg
        }
        width: Math.min(420, stage.width - 2 * Theme.lg)
        height: upNext.height + 2 * Theme.md
        radius: Theme.radiusLarge
        color: Qt.alpha(Theme.surface, 0.9)
        border.width: Theme.borderWidth
        border.color: Theme.accent
        Column {
            id: upNext
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.md }
            spacing: Theme.sm
            Text {
                text: qsTr("UP NEXT IN %1").arg(root.videos.countdown)
                font { family: Theme.mono; pixelSize: 11 }
                color: Theme.accent
            }
            Text {
                width: parent.width
                text: root.videos.upNext
                elide: Text.ElideRight
                font { family: Theme.headline; pixelSize: 16; variableAxes: ({ "wght": 600 }) }
                color: Theme.text
            }
            Row {
                spacing: Theme.sm
                ActionButton {
                    primary: true
                    text: qsTr("Play Now")
                    icon.name: "skip_next"
                    onClicked: root.videos.playNext()
                }
                ActionButton {
                    text: qsTr("Cancel")
                    onClicked: root.videos.cancelUpNext()
                }
            }
        }
    }

    MouseArea {
        anchors.fill: stage
        hoverEnabled: true
        cursorShape: root.controlsVisible ? Qt.ArrowCursor : Qt.BlankCursor
        onPositionChanged: root.wake()
        onClicked: root.player.togglePlay()
        onDoubleClicked: {
            root.player.togglePlay(); // Undo the first click's pause.
            root.fullscreenRequested(!root.fullscreen);
        }
    }

    Rectangle {
        id: header
        width: parent.width
        height: 56
        color: root.fullscreen ? Qt.alpha(Theme.surfaceLowest, 0.8) : Theme.surfaceLowest
        opacity: root.controlsVisible ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Theme.surfaceEnter } }

        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: Theme.borderWidth; color: Theme.outlineVariant }

        ActionButton {
            id: back
            anchors { left: parent.left; leftMargin: Theme.lg; verticalCenter: parent.verticalCenter }
            visible: !root.fullscreen
            text: qsTr("Back")
            icon.name: "arrow_back"
            onClicked: root.backRequested()
        }
        Text {
            anchors {
                left: root.fullscreen ? parent.left : back.right
                right: websiteButton.visible ? websiteButton.left : fullscreenButton.left
                margins: Theme.md
                verticalCenter: parent.verticalCenter
            }
            text: root.player.title
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font { family: Theme.headline; pixelSize: 15; variableAxes: ({ "wght": 600 }) }
            color: Theme.text
        }
        ActionButton {
            id: websiteButton
            anchors { right: fullscreenButton.left; rightMargin: Theme.sm; verticalCenter: parent.verticalCenter }
            visible: root.embedded
            text: qsTr("Open in Browser")
            icon.name: "open_in_new"
            onClicked: {
                if (root.player.playing)
                    root.player.togglePlay();
                Qt.openUrlExternally(root.website);
            }
        }
        ActionButton {
            id: fullscreenButton
            anchors { right: parent.right; rightMargin: Theme.lg; verticalCenter: parent.verticalCenter }
            highlighted: true
            text: root.fullscreen ? qsTr("Exit Fullscreen") : qsTr("Fullscreen")
            icon.name: root.fullscreen ? "fullscreen_exit" : "fullscreen"
            onClicked: root.fullscreenRequested(!root.fullscreen)
        }
    }

    Rectangle {
        id: controls
        width: root.contentWidth
        height: root.embedded ? 104 : 148
        x: (root.width - width) / 2
        y: root.height - height - Theme.lg
        radius: Theme.radiusLarge
        color: root.fullscreen ? Qt.alpha(Theme.surface, 0.8) : Theme.surface
        border.width: Theme.borderWidth
        border.color: Theme.outlineVariant
        opacity: root.controlsVisible && !(root.embedded && root.fullscreen) ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Theme.surfaceEnter } }
        HoverHandler { id: controlsHover }

        Column {
            anchors { fill: parent; margins: Theme.md; topMargin: Theme.sm }
            spacing: Theme.sm

            Item {
                width: parent.width
                height: 36
                SeekBar {
                    id: seekBar
                    width: parent.width
                    thickness: 8
                    player: root.player
                    chapters: root.chapters.chapters
                }
                Text {
                    anchors { left: parent.left; bottom: parent.bottom }
                    width: parent.width / 2
                    elide: Text.ElideRight
                    text: Theme.formatTime(seekBar.shownPosition) + (seekBar.shownChapter !== "" ? "  ·  " + seekBar.shownChapter : "")
                    font { family: Theme.mono; pixelSize: 11 }
                    color: Theme.text
                }
                Text {
                    anchors { right: parent.right; bottom: parent.bottom }
                    text: Theme.formatTime(root.player.duration)
                    font { family: Theme.mono; pixelSize: 11 }
                    color: Theme.textMuted
                }
            }
            Item {
                width: parent.width
                height: 36
                Row {
                    spacing: Theme.sm
                    IconButton {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: !root.embedded
                        enabled: root.videos.hasPrevious
                        label: qsTr("Previous video")
                        icon.name: "skip_previous"
                        iconSize: 22
                        onClicked: root.videos.playPrevious()
                    }
                    IconButton {
                        primary: true
                        label: root.player.playing ? qsTr("Pause") : qsTr("Play")
                        icon.name: root.player.playing ? "pause" : "play_arrow"
                        onClicked: root.player.togglePlay()
                    }
                    IconButton {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: !root.embedded
                        enabled: root.videos.hasNext
                        label: qsTr("Next video")
                        icon.name: "skip_next"
                        iconSize: 22
                        onClicked: root.videos.playNext()
                    }
                    Item { width: Theme.sm; height: 1 }
                    IconButton {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: root.chapters.chapters.length > 0
                        label: qsTr("Previous chapter")
                        icon.name: "keyboard_double_arrow_left"
                        iconSize: 22
                        onClicked: root.chapters.previous()
                    }
                    IconButton {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: root.chapters.chapters.length > 0
                        label: qsTr("Next chapter")
                        icon.name: "keyboard_double_arrow_right"
                        iconSize: 22
                        onClicked: root.chapters.next()
                    }
                    Item { width: Theme.sm; height: 1 }
                    IconButton {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: !root.embedded
                        label: active ? qsTr("Looping the series or folder") : qsTr("Loop the series or folder")
                        icon.name: "repeat"
                        iconSize: 20
                        active: root.videos.repeat === VideoController.RepeatFolder
                        onClicked: root.videos.repeat = active ? VideoController.RepeatOff : VideoController.RepeatFolder
                    }
                    IconButton {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: !root.embedded
                        label: active ? qsTr("Looping this video") : qsTr("Loop this video")
                        icon.name: "repeat_one"
                        iconSize: 20
                        active: root.videos.repeat === VideoController.RepeatOne
                        onClicked: root.videos.repeat = active ? VideoController.RepeatOff : VideoController.RepeatOne
                    }
                    IconButton {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: !root.embedded
                        label: active ? qsTr("The next episode plays automatically") : qsTr("Play the next episode automatically")
                        icon.name: "autoplay"
                        iconSize: 20
                        active: root.videos.autoNext
                        onClicked: root.videos.autoNext = !active
                    }
                    Item { width: Theme.sm; height: 1 }
                    SpeedBox { visible: !root.embedded; anchors.verticalCenter: parent.verticalCenter; player: root.player }
                    Item { width: Theme.sm; height: 1 }
                    IconButton {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: !root.embedded
                        label: qsTr("Save the picture")
                        icon.name: "photo_camera"
                        iconSize: 20
                        onClicked: root.picture.takeScreenshot()
                    }
                    IconButton {
                        id: pictureButton
                        anchors.verticalCenter: parent.verticalCenter
                        visible: !root.embedded
                        label: qsTr("Picture settings")
                        icon.name: "aspect_ratio"
                        iconSize: 20
                        active: root.picture.changed
                        onClicked: pictureMenu.visible ? pictureMenu.close() : pictureMenu.open()
                        PictureMenu {
                            id: pictureMenu
                            x: Math.round((pictureButton.width - width) / 2)
                            y: -height - Theme.md
                            picture: root.picture
                        }
                    }
                }
                VolumeControl {
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    showPercent: true
                    player: root.player
                }
            }
            RowLayout {
                visible: !root.embedded
                width: parent.width
                height: 32
                spacing: Theme.sm
                OptionBox {
                    id: chapterBox
                    visible: root.chapters.chapters.length > 0
                    Layout.fillWidth: true
                    opensUpwards: true
                    options: root.chapters.chapters
                    current: root.chapters.current
                    onSelected: value => root.chapters.play(value)
                    Accessible.name: qsTr("Chapter")
                }
                OptionBox {
                    id: audioBox
                    Layout.fillWidth: true
                    opensUpwards: true
                    enabled: root.tracks.audioTracks.length > 0
                    options: root.tracks.audioTracks
                    current: root.tracks.audioTrack
                    onSelected: value => root.tracks.audioTrack = value
                    Accessible.name: qsTr("Audio track")
                }
                OptionBox {
                    id: subtitleBox
                    Layout.fillWidth: true
                    opensUpwards: true
                    options: root.tracks.subtitleTracks
                    current: root.tracks.subtitleTrack
                    onSelected: value => root.tracks.subtitleTrack = value
                    Accessible.name: qsTr("Subtitles")
                }
                SquareButton {
                    label: qsTr("Load a subtitle file")
                    icon.name: "upload_file"
                    onClicked: root.subtitlesRequested()
                }
                SquareButton {
                    label: qsTr("How subtitles look")
                    icon.name: "format_size"
                    onClicked: root.subtitleStyleRequested()
                }
                DelayBox {
                    label: qsTr("Sub")
                    delay: root.tracks.subtitleDelay
                    onChanged: delay => root.tracks.subtitleDelay = delay
                }
                DelayBox {
                    label: qsTr("Audio")
                    delay: root.tracks.audioDelay
                    onChanged: delay => root.tracks.audioDelay = delay
                }
            }
        }
    }
}
