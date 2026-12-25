import QtQuick
import Tempest.Ui
import Tempest.Video

Window {
    id: window

    required property PlaybackController player
    required property LibraryController library
    required property PlaylistController playlists
    required property HistoryController history
    required property StatsController stats
    required property ArtistController artist
    required property AudioController audio
    required property TrackController tracks
    required property SubtitleStyleController subtitleStyle
    required property VideoController videos
    required property AnimeController anime
    required property AnimeSyncController animeSync
    required property WatchSyncController watchSync
    required property HomeShareController homeShare
    required property StreamController streams
    required property ChapterController chapters
    required property PictureController picture
    required property LyricsController lyrics
    required property ExtensionController extensions
    required property StremioController stremio
    required property CastController cast
    required property RelatedController related
    required property RelatedController seriesRelated
    required property PresenceController presence
    required property TagController tags
    required property YouTubeEngine youtube
    /// Null in a build without Spotify.
    property QtObject spotify: null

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
        stats: window.stats
        artist: window.artist
        audio: window.audio
        tracks: window.tracks
        subtitleStyle: window.subtitleStyle
        videos: window.videos
        anime: window.anime
        animeSync: window.animeSync
        watchSync: window.watchSync
        homeShare: window.homeShare
        streams: window.streams
        chapters: window.chapters
        picture: window.picture
        lyrics: window.lyrics
        extensions: window.extensions
        stremio: window.stremio
        cast: window.cast
        related: window.related
        seriesRelated: window.seriesRelated
        presence: window.presence
        tags: window.tags
        website: window.youtube.website
        hasSpotify: window.spotify !== null
        fullscreen: window.visibility === Window.FullScreen
        onFullscreenRequested: fullscreen => {
            if (fullscreen === shell.fullscreen)
                return;
            if (fullscreen)
                window.visibilityBeforeFullscreen = window.visibility;
            window.visibility = fullscreen ? Window.FullScreen : window.visibilityBeforeFullscreen;
        }
    }
    // The web view is a small browser, so it only exists while it is needed.
    Loader {
        id: youtubeLoader
        // Inside the view, "window" means the view's own window.
        readonly property YouTubeEngine engine: window.youtube
        parent: shell.videoHost
        anchors { fill: parent; margins: window.visibility === Window.FullScreen ? 0 : 1 }
        active: window.youtube.page.toString() !== ""
        visible: window.youtube.shown && window.player.errorText === ""
        sourceComponent: YouTubeView { youtube: youtubeLoader.engine }
    }
    // YouTube's rules do not allow playing out of sight.
    Binding {
        target: window.youtube
        property: "shown"
        value: shell.page === "video" && !shell.stageCovered && window.visibility !== Window.Minimized
    }
    Connections {
        target: window.youtube
        function onShowRequested() { shell.showVideo(); }
    }
    // The page is missing in a build without Spotify, so it is found by name.
    Loader {
        parent: shell.spotifyHost
        anchors.fill: parent
        Component.onCompleted: {
            if (window.spotify !== null)
                setSource(Qt.resolvedUrl("SpotifyPage.qml"), { spotify: window.spotify, player: window.player });
        }
    }
    Loader {
        id: spotifyStats
        parent: shell.spotifyStatsHost
        anchors.fill: parent
        Component.onCompleted: {
            if (window.spotify !== null)
                setSource(Qt.resolvedUrl("SpotifyStats.qml"), { spotify: window.spotify });
        }
    }
    Connections {
        target: spotifyStats.item
        ignoreUnknownSignals: true
        function onSignInRequested() { shell.page = "spotify"; }
    }
    Connections {
        target: window.spotify
        ignoreUnknownSignals: true
        function onArtistOpened() { shell.page = "spotify"; }
    }
    VideoSurface {
        objectName: "videoSurface"
        parent: shell.videoHost
        anchors.fill: parent
    }
}
