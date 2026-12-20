pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// One series: its seasons, and the episodes of one of them.
Item {
    id: root

    required property SeriesController series
    required property VideoController videos
    required property AnimeController anime
    required property AnimeSyncController animeSync
    readonly property var about: anime.details
    readonly property bool isAnime: about.id !== undefined
    property alias pageTitle: header.title
    required property LibraryController library

    function seasonName(season: int): string {
        return season === 0 ? qsTr("Specials") : qsTr("Season %1").arg(season);
    }

    PageHeader {
        id: header
        width: parent.width
        title: qsTr("Series")
        canGoBack: true
        onBackRequested: root.series.close()
    }
    ListView {
        id: list
        /// Until the user scrolls, the top stays in view while its height changes.
        property bool scrolled: false
        onMovementStarted: scrolled = true
        function keepTop(): void {
            if (!scrolled)
                positionViewAtBeginning();
        }
        readonly property string title: root.series.title
        onTitleChanged: {
            scrolled = false;
            Qt.callLater(keepTop);
        }
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom; leftMargin: Theme.lg; rightMargin: Theme.md }
        clip: true
        spacing: Theme.sm
        bottomMargin: Theme.lg
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}
        model: root.series.episodes
        delegate: VideoRow {
            id: row
            required property string episode
            width: list.width - Theme.md
            label: episode.includes(" ") ? episode : qsTr("Episode %1").arg(episode.slice(1)) // Without a title.
            artwork: root.library.artworkUrl(artworkKey)
            onClicked: root.videos.open(source, title)
            onMenuRequested: position => menu.openFor(row, position)
        }
        header: Column {
            width: list.width - Theme.md
            onHeightChanged: Qt.callLater(list.keepTop)
            topPadding: Theme.lg
            bottomPadding: Theme.md
            spacing: Theme.lg

            RowLayout {
                width: parent.width
                spacing: Theme.lg
                CoverArt {
                    Layout.alignment: Qt.AlignTop
                    implicitWidth: root.isAnime ? 160 : 240; implicitHeight: root.isAnime ? 228 : 135
                    radius: Theme.radiusLarge
                    border.color: Theme.accent
                    placeholder: "movie"
                    source: root.isAnime ? root.about.cover : root.library.artworkUrl(root.series.artworkKey)
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.sm
                    Text {
                        Layout.fillWidth: true
                        text: root.series.title
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        font { family: Theme.headline; pixelSize: 28; variableAxes: ({ "wght": 700 }) }
                        color: Theme.text
                    }
                    Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: [root.series.seasons.length === 1 ? qsTr("1 season") : qsTr("%1 seasons").arg(root.series.seasons.length),
                               root.series.episodeCount === 1 ? qsTr("1 episode") : qsTr("%1 episodes").arg(root.series.episodeCount),
                               root.isAnime && root.about.episodes > 0 ? qsTr("Season %1 has %2").arg(root.series.season).arg(root.about.episodes) : "",
                               qsTr("%1 watched").arg(root.series.watchedCount)].filter(part => part !== "").join(" · ")
                        font { family: Theme.body; pixelSize: 14 }
                        color: Theme.textMuted
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: root.isAnime
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                        text: root.isAnime ? [root.about.format, root.about.year > 0 ? root.about.year : "", root.about.studio,
                               root.about.score > 0 ? qsTr("Score %1%").arg(root.about.score) : "",
                               root.about.genres.slice(0, 4).join(", ")].filter(part => part !== "").join(" · ") : ""
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.accent
                    }
                    Text {
                        id: description
                        property bool open: false
                        Layout.fillWidth: true
                        visible: text !== ""
                        wrapMode: Text.Wrap
                        maximumLineCount: open ? 100 : 4
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                        text: root.isAnime ? root.about.description : ""
                        font { family: Theme.body; pixelSize: 14 }
                        color: Theme.textMuted
                        onTextChanged: open = false
                    }
                    ActionButton {
                        visible: description.visible && (description.truncated || description.open)
                        text: description.open ? qsTr("Show Less") : qsTr("Show More")
                        icon.name: description.open ? "expand_less" : "expand_more"
                        onClicked: description.open = !description.open
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: Theme.sm
                        ActionButton {
                            large: true
                            primary: true
                            text: (root.series.nextIsStarted ? qsTr("Resume %1") : qsTr("Play %1")).arg(root.series.nextLabel)
                            icon.name: "play_arrow"
                            onClicked: root.series.playNext()
                        }
                        ActionButton {
                            large: true
                            text: root.series.seasonWatched ? qsTr("Mark Season as Unwatched") : qsTr("Mark Season as Watched")
                            icon.name: root.series.seasonWatched ? "radio_button_unchecked" : "check_circle"
                            onClicked: root.series.setSeasonWatched(!root.series.seasonWatched)
                        }
                        ActionButton {
                            visible: root.isAnime
                            large: true
                            text: qsTr("Open at AniList")
                            icon.name: "open_in_new"
                            onClicked: Qt.openUrlExternally(root.about.address)
                        }
                        ActionButton {
                            visible: root.anime.online
                            large: true
                            text: root.isAnime ? qsTr("Wrong Anime?") : qsTr("Find Anime...")
                            icon.name: "search"
                            onClicked: animeDialog.ask()
                        }
                    }
                }
            }
            Row {
                visible: root.animeSync.canTrack
                spacing: Theme.md
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("On your AniList:")
                    font { family: Theme.body; pixelSize: 13 }
                    color: Theme.textMuted
                }
                SelectBox {
                    id: status
                    readonly property int wanted: root.animeSync.status
                    Accessible.name: qsTr("Status on AniList")
                    textRole: "text"
                    // In the order of AnimeSyncController.Status.
                    model: [qsTr("Not on the list"), qsTr("Watching"), qsTr("Planned"), qsTr("Paused"), qsTr("Dropped"), qsTr("Completed"),
                            qsTr("Rewatching")].map(text => ({ text }))
                    currentIndex: wanted
                    onActivated: index => {
                        root.animeSync.status = index;
                        currentIndex = Qt.binding(() => wanted); // Shows what the service has.
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.animeSync.episodes > 0 ? qsTr("%1 / %2 episodes").arg(root.animeSync.progress).arg(root.animeSync.episodes)
                                                      : qsTr("%1 episodes").arg(root.animeSync.progress)
                    font { family: Theme.mono; pixelSize: 12 }
                    color: Theme.accent
                }
            }
            TabStrip {
                visible: root.series.seasons.length > 1 && root.series.seasons.length <= 6
                options: root.series.seasons.map(season => ({ value: season, text: root.seasonName(season) }))
                current: root.series.season
                onSelected: season => root.series.season = season
            }
            SelectBox {
                visible: root.series.seasons.length > 6
                Accessible.name: qsTr("Season")
                textRole: "text"
                model: root.series.seasons.map(season => ({ text: root.seasonName(season) }))
                currentIndex: root.series.seasons.indexOf(root.series.season)
                onActivated: index => root.series.season = root.series.seasons[index]
            }
        }
    }
    VideoMenu { id: menu; videos: root.videos }
    AnimeDialog { id: animeDialog; anime: root.anime; series: root.series }
}
