import QtQuick
import QtQuick.Dialogs

// The whole window: sidebar, current page and mini player.
Item {
    id: root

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
    /// Of the title in the catalog, and of the series in the library.
    required property RelatedController related
    required property RelatedController seriesRelated
    required property PresenceController presence
    required property TagController tags
    /// Set while a player from this website covers the stage.
    property url website
    readonly property bool embedded: website.toString() !== ""
    /// Something lies over the stage, which an embedded player would hide.
    readonly property bool stageCovered: shortcutsDialog.visible || subtitleStyleDialog.visible || dropArea.containsDrag
    property string pageBeforeVideo: "home"
    property bool fullscreen: false
    property string page: "home"
    property string pageBeforeNowPlaying: "home"
    property string lastVideoPage: "videos" ///< Both show the open series.
    property string pageBeforeArtist: "music"
    /// Where the video picture belongs right now. It stays loaded, hidden
    /// behind the page, while another page is open.
    /// Filled with the Spotify page, unless the build has none.
    property bool hasSpotify: false
    readonly property Item spotifyHost: spotifyArea
    readonly property Item spotifyStatsHost: statsPage.spotifyHost
    readonly property Item videoHost: page === "video" ? videoPage.stage : hiddenHost

    signal fullscreenRequested(bool fullscreen)

    /// Looks for a title in the catalog; without a source, opens its page instead.
    function searchOnline(title: string, address: string): void {
        if (extensions.sources.length === 0) {
            Qt.openUrlExternally(address);
            return;
        }
        catalogPage.find(title);
        page = "catalog";
    }
    function showVideo(): void {
        if (page !== "video")
            pageBeforeVideo = page;
        page = "video";
    }
    function expandPlayer(): void {
        if (player.hasVideo)
            return showVideo();
        // Otherwise Back would lead from one to the other and never out.
        if (page !== "artist" || pageBeforeArtist !== "nowplaying")
            pageBeforeNowPlaying = page;
        page = "nowplaying";
    }
    function showAnimeSettings(): void {
        page = "settings";
        settingsPage.showAnime();
    }
    function leaveArtist(): void {
        if (!artist.back())
            page = pageBeforeArtist === "nowplaying" && !player.hasMedia ? "music" : pageBeforeArtist;
    }
    function askForPlaylist(trackIds: var): void {
        nameDialog.ask(qsTr("New playlist"), qsTr("Create"), "", name => root.playlists.create(name, trackIds));
    }

    focus: true
    Keys.onPressed: event => {
        event.accepted = shortcuts.handle(event);
        videoPage.wake();
    }
    // Otherwise a search field of the last page would keep the keyboard.
    onPageChanged: {
        forceActiveFocus();
        if (page === "url")
            urlPage.focusAddress();
        if (page === "videos" || page === "anime" || page === "home")
            videos.reload(); // A video may still be playing.
        if (page === "videos" || page === "anime") {
            if (page !== lastVideoPage)
                videos.opened.close();
            lastVideoPage = page;
        }
    }

    Shortcuts {
        id: shortcuts
        player: root.player
        tracks: root.tracks
        chapters: root.chapters
        picture: root.picture
        onVideo: root.page === "video"
        onPageRequested: page => {
            root.fullscreenRequested(false);
            root.page = page;
        }
        onSearchRequested: {
            root.fullscreenRequested(false);
            root.page = "music";
            musicPage.focusSearch();
        }
        onOpenRequested: fileDialog.open()
        onFullscreenRequested: root.fullscreenRequested(!root.fullscreen)
        onEscapeRequested: {
            if (videoPage.visible && videoPage.closeMenu())
                return;
            if (root.fullscreen)
                root.fullscreenRequested(false);
            else if (root.page === "nowplaying")
                root.page = root.pageBeforeNowPlaying;
            else if (root.page === "artist")
                root.leaveArtist();
            else if (root.page === "videos" || root.page === "anime")
                root.videos.opened.close();
            else if (root.page === "catalog")
                root.extensions.closeItem();
        }
        onNowPlayingRequested: {
            if (root.player.hasMedia && root.page !== "nowplaying")
                root.expandPlayer();
        }
        onFavoriteRequested: {
            const trackId = root.player.trackId;
            if (trackId !== "")
                root.playlists.setFavorite(trackId, !root.playlists.isFavorite(trackId));
        }
        onHelpRequested: shortcutsDialog.open()
        onNoticeShown: text => toast.show(text)
    }

    Connections {
        target: root.player
        function onHasVideoChanged() {
            if (root.player.hasVideo)
                root.showVideo();
        }
        function onMediaChanged() {
            if (!root.player.hasMedia && root.page === "nowplaying")
                root.page = root.pageBeforeNowPlaying;
        }
        function onFinished() {
            if (root.videos.upNext === "") // Otherwise the next one follows.
                root.fullscreenRequested(false);
        }
    }

    Connections {
        target: Links
        function onArtistRequested(name) { root.artist.open(name, root.page === "artist"); }
    }
    Connections {
        target: root.artist
        function onOpened() {
            if (root.page !== "artist")
                root.pageBeforeArtist = root.page;
            root.page = "artist";
        }
    }

    Item { id: hiddenHost; anchors.fill: parent }
    Rectangle { anchors.fill: parent; color: Theme.background }
    // The theme's background art, if it has one and it is switched on; otherwise the player's ornaments.
    ThemeArt {
        id: themeArt
        anchors.fill: parent
        visible: root.page !== "video" && Theme.tempest && TempestLook.art && parts.length > 0
        running: visible && Qt.application.state === Qt.ApplicationActive
    }
    Ornaments {
        anchors.fill: parent
        visible: root.page !== "video" && !themeArt.visible
        animated: visible && Qt.application.state === Qt.ApplicationActive
    }

    Sidebar {
        id: sidebar
        visible: root.page !== "video"
        height: parent.height
        page: root.page
        hasVideo: root.player.hasVideo
        hasSpotify: root.hasSpotify
        onPageRequested: page => page === "video" ? root.showVideo() : root.page = page
    }
    Item {
        id: pageArea
        anchors {
            left: sidebar.right; right: parent.right
            top: parent.top; bottom: miniPlayer.visible ? miniPlayer.top : parent.bottom
        }
    }
    HomePage {
        visible: root.page === "home"
        anchors.fill: pageArea
        library: root.library
        history: root.history
        videos: root.videos
        onOpenRequested: fileDialog.open()
        onPageRequested: page => root.page = page
        onSearchRequested: text => {
            root.library.searchText = text;
            root.page = "music";
        }
    }
    PlaylistsPage {
        visible: root.page === "playlists"
        anchors.fill: pageArea
        playlists: root.playlists
        library: root.library
        player: root.player
        nameDialog: nameDialog
        confirmDialog: confirmDialog
        onMenuRequested: (trackIds, position) => trackMenu.openFor(trackIds, position)
    }
    HistoryPage {
        visible: root.page === "history"
        anchors.fill: pageArea
        history: root.history
        confirmDialog: confirmDialog
    }
    StatsPage {
        id: statsPage
        visible: root.page === "stats"
        anchors.fill: pageArea
        stats: root.stats
        library: root.library
        hasSpotify: root.hasSpotify
    }
    QueuePage {
        visible: root.page === "queue"
        anchors.fill: pageArea
        player: root.player
        onSaveRequested: trackIds => root.askForPlaylist(trackIds)
    }
    MusicPage {
        id: musicPage
        visible: root.page === "music"
        anchors.fill: pageArea
        library: root.library
        player: root.player
        playlists: root.playlists
        onMenuRequested: (trackIds, position) => trackMenu.openFor(trackIds, position)
        onAddFolderRequested: folderDialog.open()
    }
    ArtistPage {
        visible: root.page === "artist"
        anchors.fill: pageArea
        artist: root.artist
        library: root.library
        player: root.player
        playlists: root.playlists
        onBackRequested: root.leaveArtist()
        onAlbumRequested: albumId => {
            root.library.showAlbum(albumId);
            root.page = "music";
        }
        onMenuRequested: (trackIds, position) => trackMenu.openFor(trackIds, position)
    }
    VideosPage {
        visible: root.page === "videos"
        anchors.fill: pageArea
        videos: root.videos
        anime: root.anime
        animeSync: root.animeSync
        library: root.library
        onAddFolderRequested: folderDialog.open()
        related: root.seriesRelated
        onSearchRequested: (title, page) => root.searchOnline(title, page)
    }
    AnimePage {
        visible: root.page === "anime"
        anchors.fill: pageArea
        videos: root.videos
        anime: root.anime
        animeSync: root.animeSync
        library: root.library
        onAccountRequested: root.showAnimeSettings()
        related: root.seriesRelated
        onSearchRequested: (title, page) => root.searchOnline(title, page)
    }
    Item {
        id: spotifyArea
        visible: root.page === "spotify"
        anchors.fill: pageArea
    }
    PluginsPage {
        visible: root.page === "plugins"
        anchors.fill: pageArea
        extensions: root.extensions
        onOpenRequested: where => {
            catalogPage.view = where;
            root.page = "catalog";
        }
        stremio: root.stremio
        onMangayomiRequested: root.page = "extensions"
        onStremioRequested: root.page = "stremio"
    }
    StremioPage {
        visible: root.page === "stremio"
        anchors.fill: pageArea
        extensions: root.extensions
        stremio: root.stremio
        confirmDialog: confirmDialog
        onBackRequested: root.page = "plugins"
        onCatalogRequested: id => {
            root.extensions.openSource(id);
            root.page = "catalog";
        }
    }
    ExtensionsPage {
        visible: root.page === "extensions"
        anchors.fill: pageArea
        extensions: root.extensions
        confirmDialog: confirmDialog
        onBackRequested: root.page = "plugins"
        onCatalogRequested: id => {
            root.extensions.openSource(id);
            root.page = "catalog";
        }
    }
    CatalogPage {
        id: catalogPage
        visible: root.page === "catalog"
        anchors.fill: pageArea
        extensions: root.extensions
        cast: root.cast
        related: root.related
        anime: root.anime
        animeSync: root.animeSync
        onExtensionsRequested: root.page = "plugins"
        onAccountRequested: root.showAnimeSettings()
    }
    UrlPage {
        id: urlPage
        visible: root.page === "url"
        anchors.fill: pageArea
        streams: root.streams
    }
    Binding { target: root.streams; property: "watching"; value: root.page === "url" }
    SettingsPage {
        id: settingsPage
        visible: root.page === "settings"
        anchors.fill: pageArea
        library: root.library
        player: root.player
        audio: root.audio
        presence: root.presence
        lyrics: root.lyrics
        anime: root.anime
        animeSync: root.animeSync
        watchSync: root.watchSync
        homeShare: root.homeShare
        onAddFolderRequested: folderDialog.open()
        onShortcutsRequested: shortcutsDialog.open()
        onSubtitleStyleRequested: subtitleStyleDialog.open()
    }
    NowPlayingPage {
        visible: root.page === "nowplaying"
        anchors.fill: pageArea
        player: root.player
        chapters: root.chapters
        playlists: root.playlists
        lyrics: root.lyrics
        artwork: miniPlayer.artwork
        onBackRequested: root.page = root.pageBeforeNowPlaying
        onQueueRequested: root.page = "queue"
        onMenuRequested: (trackIds, position) => trackMenu.openFor(trackIds, position)
    }
    MiniPlayer {
        id: miniPlayer
        visible: root.page !== "video" && root.page !== "nowplaying" && root.player.hasMedia
        anchors { left: sidebar.right; right: parent.right; bottom: parent.bottom }
        player: root.player
        playlists: root.playlists
        onQueueRequested: root.page = "queue"
        artwork: root.library.artworkUrl(root.player.artworkKey)
        onExpandRequested: root.expandPlayer()
    }
    VideoPage {
        id: videoPage
        visible: root.page === "video"
        anchors.fill: parent
        player: root.player
        tracks: root.tracks
        chapters: root.chapters
        videos: root.videos
        picture: root.picture
        fullscreen: root.fullscreen
        website: root.website
        onSubtitlesRequested: subtitleDialog.open()
        onSubtitleStyleRequested: subtitleStyleDialog.open()
        onBackRequested: root.page = root.pageBeforeVideo
        onFullscreenRequested: fullscreen => root.fullscreenRequested(fullscreen)
    }

    Rectangle {
        visible: errorLabel.text !== ""
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 72 }
        width: Math.min(errorLabel.implicitWidth + 2 * Theme.md, parent.width - 2 * Theme.lg)
        height: errorLabel.height + 2 * Theme.sm
        radius: Theme.radius
        color: Theme.errorContainer
        Text {
            id: errorLabel
            anchors.centerIn: parent
            width: Math.min(implicitWidth, root.width - 2 * Theme.lg - 2 * Theme.md)
            wrapMode: Text.Wrap
            // That page has its own place for it.
            text: (root.page === "url" ? "" : root.player.errorText) || root.library.errorText
            font { family: Theme.body; pixelSize: 14 }
            color: Theme.textOnError
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
    }

    NameDialog { id: nameDialog }
    ConfirmDialog { id: confirmDialog }
    SubtitleDialog { id: subtitleStyleDialog; objectName: "subtitleStyleDialog"; look: root.subtitleStyle }
    ShortcutsDialog { id: shortcutsDialog; shortcuts: shortcuts }
    TrackMenu {
        id: trackMenu
        playlists: root.playlists
        onNewPlaylistRequested: trackIds => root.askForPlaylist(trackIds)
        onEditRequested: trackIds => root.tags.edit(trackIds)
    }
    TagEditor { tags: root.tags }
    Toast {
        id: toast
        anchors.horizontalCenter: root.page === "video" ? root.horizontalCenter : pageArea.horizontalCenter
        // Above the video's controls.
        y: root.page === "video" ? (root.embedded ? 12 : 72) : pageArea.y + pageArea.height - height - Theme.md
    }
    Connections {
        target: root.videos
        function onResumed(positionMs) {
            toast.show(qsTr("Continued at %1. Press Home to start over.").arg(Theme.formatTime(positionMs)));
        }
    }
    Connections {
        target: root.tracks
        function onSubtitlesRejected() { toast.show(qsTr("This subtitle file could not be read.")); }
    }
    Connections {
        target: root.picture
        function onScreenshotTaken(name) { toast.show(name !== "" ? qsTr("Saved as %1").arg(name) : qsTr("The picture could not be saved.")); }
    }
    Connections {
        target: root.tags
        function onNotice(text) { toast.show(text); }
    }
    Connections {
        target: root.extensions
        function onNotice(text) { toast.show(text); }
    }
    Connections {
        target: root.stremio
        function onNotice(text) { toast.show(text); }
    }
    Connections {
        target: root.animeSync
        function onNotice(text) { toast.show(text); }
    }
    Connections {
        target: root.playlists
        function onNotice(text) { toast.show(text); }
    }

    DropArea {
        id: dropArea
        anchors.fill: parent
        onEntered: drag => drag.accepted = drag.hasUrls
        onDropped: drop => {
            if (root.player.hasVideo && TrackController.isSubtitleFile(drop.urls[0]))
                root.tracks.addSubtitles(drop.urls[0]);
            else
                root.videos.open(drop.urls[0]);
        }
        Rectangle {
            anchors { fill: parent; margins: Theme.sm }
            visible: dropArea.containsDrag
            radius: Theme.radiusLarge
            color: Qt.alpha(Theme.accent, 0.2)
            border { width: 2; color: Theme.accent }
        }
    }
    FolderDialog {
        id: folderDialog
        title: qsTr("Choose a folder with music or videos")
        onAccepted: root.library.addFolder(selectedFolder)
    }
    FileDialog {
        id: subtitleDialog
        title: qsTr("Load a subtitle file")
        nameFilters: [qsTr("Subtitles") + " (*.srt *.ass *.ssa *.vtt *.sub *.sup)", qsTr("All files") + " (*)"]
        onAccepted: root.tracks.addSubtitles(selectedFile)
    }
    FileDialog {
        id: fileDialog
        title: qsTr("Open a music or video file")
        nameFilters: [
            qsTr("Music and video") + " (*.flac *.mp3 *.wav *.m4a *.aac *.opus *.ogg *.mkv *.mp4 *.webm *.avi *.mov)",
            qsTr("All files") + " (*)"
        ]
        onAccepted: root.videos.open(selectedFile)
    }
}
