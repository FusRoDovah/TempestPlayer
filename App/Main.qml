import QtQuick
import Tempest.Ui
import Tempest.Video

Window {
    id: window

    required property PlaybackController player
    required property LibraryController library
    required property PlaylistController playlists
    required property HistoryController history
    required property AudioController audio
    required property TrackController tracks
    required property VideoController videos

    width: 1280
    height: 800
    minimumWidth: 860
    minimumHeight: 560
    visible: true
    title: player.hasMedia ? player.title + " - TempestPlayer" : "TempestPlayer"
    color: Theme.background

    property int visibilityBeforeFullscreen: Window.Windowed

    Shell {
        id: shell
        anchors.fill: parent
        player: window.player
        library: window.library
        playlists: window.playlists
        history: window.history
        audio: window.audio
        tracks: window.tracks
        videos: window.videos
        fullscreen: window.visibility === Window.FullScreen
        onFullscreenRequested: fullscreen => {
            if (fullscreen === shell.fullscreen)
                return;
            if (fullscreen)
                window.visibilityBeforeFullscreen = window.visibility;
            window.visibility = fullscreen ? Window.FullScreen : window.visibilityBeforeFullscreen;
        }
    }
    VideoSurface {
        objectName: "videoSurface"
        parent: shell.videoHost
        anchors.fill: parent
    }
}
