import QtQuick

// Every keyboard shortcut, for handling and for the list that explains them.
QtObject {
    id: root

    required property PlaybackController player
    required property TrackController tracks
    required property ChapterController chapters
    required property PictureController picture
    required property bool onVideo
    signal pageRequested(string page)
    signal searchRequested()
    signal openRequested()
    signal fullscreenRequested()
    signal escapeRequested()
    signal nowPlayingRequested()
    signal favoriteRequested()
    signal helpRequested()
    /// For changes that are not visible otherwise.
    signal noticeShown(string text)

    readonly property var speeds: [0.5, 0.75, 1, 1.25, 1.5, 2]
    function changeSpeed(step: int): void {
        const next = step > 0 ? speeds.find(speed => speed > player.speed)
                              : speeds.filter(speed => speed < player.speed).pop();
        if (next !== undefined)
            setSpeed(next);
    }
    function setSpeed(speed: real): void {
        player.speed = speed;
        noticeShown(qsTr("Speed: %1x").arg(speed));
    }

    function showChapter(title: string): void {
        if (title !== "")
            noticeShown(qsTr("Chapter: %1").arg(title));
    }

    function moveSubtitles(step: int): void {
        tracks.subtitleDelay = tracks.subtitleDelay + step;
        noticeShown(qsTr("Subtitle delay: %1 ms").arg(tracks.subtitleDelay));
    }

    /// A key that "repeats" keeps working while it is held down.
    readonly property var groups: [
        {
            title: qsTr("Playback"),
            shortcuts: [
                { keys: qsTr("Space"), text: qsTr("Play or pause"), key: Qt.Key_Space, run: () => player.togglePlay() },
                { keys: "←", text: qsTr("Back 5 seconds"), key: Qt.Key_Left, repeats: true, run: () => player.seekBy(-5000) },
                { keys: "→", text: qsTr("Forward 5 seconds"), key: Qt.Key_Right, repeats: true, run: () => player.seekBy(5000) },
                { keys: qsTr("Ctrl+←"), text: qsTr("Previous track"), key: Qt.Key_Left, ctrl: true, run: () => player.previous() },
                { keys: qsTr("Ctrl+→"), text: qsTr("Next track"), key: Qt.Key_Right, ctrl: true, run: () => player.next() },
                { keys: "↑", text: qsTr("Louder"), key: Qt.Key_Up, repeats: true, run: () => player.volume = player.volume + 0.05 },
                { keys: "↓", text: qsTr("Quieter"), key: Qt.Key_Down, repeats: true, run: () => player.volume = player.volume - 0.05 },
                { keys: "M", text: qsTr("Mute"), key: Qt.Key_M, run: () => player.muted = !player.muted },
                { keys: qsTr("Ctrl+↑"), text: qsTr("Faster"), key: Qt.Key_Up, ctrl: true, run: () => changeSpeed(1) },
                { keys: qsTr("Ctrl+↓"), text: qsTr("Slower"), key: Qt.Key_Down, ctrl: true, run: () => changeSpeed(-1) },
                { keys: qsTr("Ctrl+0"), text: qsTr("Normal speed"), key: Qt.Key_0, ctrl: true, run: () => setSpeed(1) },
                { keys: "S", text: qsTr("Shuffle"), key: Qt.Key_S, run: () => player.shuffle = !player.shuffle },
                { keys: "R", text: qsTr("Repeat"), key: Qt.Key_R, run: () => player.repeat = (player.repeat + 1) % 3 },
                { keys: "L", text: qsTr("Add or remove favorite"), key: Qt.Key_L, run: () => favoriteRequested() },
                { keys: qsTr("Home"), text: qsTr("Start over"), key: Qt.Key_Home, run: () => player.seek(0) },
                { keys: qsTr("Page Up / Down"), text: qsTr("Previous or next chapter"), key: Qt.Key_PageUp, run: () => showChapter(chapters.previous()) },
                { hidden: true, key: Qt.Key_PageDown, run: () => showChapter(chapters.next()) }
            ]
        },
        {
            title: qsTr("Window"),
            shortcuts: [
                { keys: qsTr("Ctrl+O"), text: qsTr("Open a file"), key: Qt.Key_O, ctrl: true, run: () => openRequested() },
                { keys: qsTr("Ctrl+U"), text: qsTr("Open a URL"), key: Qt.Key_U, ctrl: true, run: () => pageRequested("url") },
                { keys: qsTr("Ctrl+F"), text: qsTr("Search your music"), key: Qt.Key_F, ctrl: true, run: () => searchRequested() },
                { keys: qsTr("Ctrl+1"), text: qsTr("Home"), key: Qt.Key_1, ctrl: true, run: () => pageRequested("home") },
                { keys: qsTr("Ctrl+2"), text: qsTr("Music"), key: Qt.Key_2, ctrl: true, run: () => pageRequested("music") },
                { keys: qsTr("Ctrl+3"), text: qsTr("Videos"), key: Qt.Key_3, ctrl: true, run: () => pageRequested("videos") },
                { keys: qsTr("Ctrl+4"), text: qsTr("Playlists"), key: Qt.Key_4, ctrl: true, run: () => pageRequested("playlists") },
                { keys: qsTr("Ctrl+5"), text: qsTr("History"), key: Qt.Key_5, ctrl: true, run: () => pageRequested("history") },
                { keys: qsTr("Ctrl+6"), text: qsTr("Settings"), key: Qt.Key_6, ctrl: true, run: () => pageRequested("settings") },
                { keys: qsTr("Ctrl+7"), text: qsTr("Statistics"), key: Qt.Key_7, ctrl: true, run: () => pageRequested("stats") },
                { keys: qsTr("Ctrl+8"), text: qsTr("Anime"), key: Qt.Key_8, ctrl: true, run: () => pageRequested("anime") },
                { keys: "Q", text: qsTr("Play Queue"), key: Qt.Key_Q, run: () => pageRequested("queue") },
                { keys: "N", text: qsTr("Now Playing"), key: Qt.Key_N, run: () => nowPlayingRequested() },
                { keys: "F", text: qsTr("Fullscreen video"), key: Qt.Key_F, videoOnly: true, run: () => fullscreenRequested() },
                { keys: qsTr("Esc"), text: qsTr("Leave fullscreen or Now Playing"), key: Qt.Key_Escape, run: () => escapeRequested() },
                { keys: "C", text: qsTr("Next subtitles (video)"), key: Qt.Key_C, videoOnly: true, run: () => noticeShown(qsTr("Subtitles: %1").arg(tracks.nextSubtitleTrack())) },
                { keys: "A", text: qsTr("Next audio track (video)"), key: Qt.Key_A, videoOnly: true, run: () => noticeShown(qsTr("Audio: %1").arg(tracks.nextAudioTrack())) },
                { keys: "G / H", text: qsTr("Subtitles earlier or later"), key: Qt.Key_G, videoOnly: true, repeats: true, run: () => moveSubtitles(-50) },
                { hidden: true, key: Qt.Key_H, videoOnly: true, repeats: true, run: () => moveSubtitles(50) },
                { keys: ", / .", text: qsTr("Previous or next picture (video)"), key: Qt.Key_Comma, videoOnly: true, repeats: true, run: () => picture.step(false) },
                { hidden: true, key: Qt.Key_Period, videoOnly: true, repeats: true, run: () => picture.step(true) },
                { keys: "P", text: qsTr("Save the picture (video)"), key: Qt.Key_P, videoOnly: true, run: () => picture.takeScreenshot() },
                { keys: "X", text: qsTr("Next aspect ratio (video)"), key: Qt.Key_X, videoOnly: true, run: () => noticeShown(qsTr("Aspect ratio: %1").arg(picture.nextAspect())) },
                { keys: "Z", text: qsTr("Next crop (video)"), key: Qt.Key_Z, videoOnly: true, run: () => noticeShown(qsTr("Crop: %1").arg(picture.nextCrop())) },
                { keys: "F1", text: qsTr("Show this list"), key: Qt.Key_F1, run: () => helpRequested() }
            ]
        }
    ]

    /// Returns whether the key belongs to a shortcut.
    function handle(event: var): bool {
        const modifiers = event.modifiers & ~Qt.KeypadModifier;
        for (const group of groups) {
            for (const shortcut of group.shortcuts) {
                if (shortcut.key !== event.key || modifiers !== (shortcut.ctrl ? Qt.ControlModifier : Qt.NoModifier)
                        || (shortcut.videoOnly && !onVideo))
                    continue;
                if (!event.isAutoRepeat || shortcut.repeats)
                    shortcut.run();
                return true;
            }
        }
        return false;
    }
}
