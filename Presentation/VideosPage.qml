pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

Item {
    id: root

    required property VideoController videos
    required property AnimeController anime
    required property AnimeSyncController animeSync
    required property LibraryController library
    required property RelatedController related
    readonly property bool showsGrid: videos.view === VideoController.Series || videos.view === VideoController.Films
    signal addFolderRequested()
    /// For a title that is not in the library, with its page at AniList.
    signal searchRequested(string title, string page)

    SeriesPage {
        anchors.fill: parent
        visible: root.videos.opened.isOpen
        series: root.videos.opened
        videos: root.videos
        anime: root.anime
        animeSync: root.animeSync
        library: root.library
        related: root.related
        onSearchRequested: (title, page) => root.searchRequested(title, page)
    }

    Item {
        id: overview
        anchors.fill: parent
        visible: !root.videos.opened.isOpen

        PageHeader {
            id: header
            width: parent.width
            title: qsTr("Video Library")
            TabStrip {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.videos.total > 0
                options: [
                    { value: VideoController.Folders, text: qsTr("Folders") },
                    { value: VideoController.Series, text: qsTr("Series") },
                    { value: VideoController.Films, text: qsTr("Films") },
                    { value: VideoController.Others, text: qsTr("Other") }
                ]
                current: root.videos.view
                onSelected: value => root.videos.view = value
            }
        }
        RowLayout {
            id: tools
            visible: root.videos.total > 0
            anchors { left: parent.left; right: parent.right; top: header.bottom; leftMargin: Theme.lg; rightMargin: Theme.lg; topMargin: Theme.md }
            height: 32
            spacing: Theme.md
            TabStrip {
                options: [
                    { value: VideoController.All, text: qsTr("All") },
                    { value: VideoController.InProgress, text: qsTr("In Progress") },
                    { value: VideoController.Unwatched, text: qsTr("Unwatched") },
                    { value: VideoController.Watched, text: qsTr("Watched") }
                ]
                current: root.videos.filter
                onSelected: value => root.videos.filter = value
            }
            SearchField {
                Layout.alignment: Qt.AlignRight
                Layout.fillWidth: true
                Layout.maximumWidth: 280
                placeholderText: qsTr("Search videos...")
                onTextChanged: root.videos.searchText = text
            }
        }

        Item {
            id: content
            anchors { left: parent.left; right: parent.right; top: tools.visible ? tools.bottom : header.bottom; bottom: parent.bottom; leftMargin: Theme.lg; rightMargin: Theme.md; topMargin: Theme.sm }

            VideoGrid {
                id: seriesGrid
                anchors.fill: parent
                visible: root.videos.view === VideoController.Series
                model: root.videos.series
                delegate: VideoCard {
                    required property string seriesId
                    required property string artworkKey
                    required property int seasonCount
                    required property int episodeCount
                    required property int watchedCount
                    width: seriesGrid.cardWidth
                    height: seriesGrid.cardHeight
                    artwork: root.library.artworkUrl(artworkKey)
                    subtitle: [seasonCount === 1 ? qsTr("1 season") : qsTr("%1 seasons").arg(seasonCount),
                               episodeCount === 1 ? qsTr("1 episode") : qsTr("%1 episodes").arg(episodeCount)].join(" · ")
                    badge: watchedCount + " / " + episodeCount
                    progress: finished ? 0 : watchedCount / episodeCount
                    finished: watchedCount === episodeCount
                    onClicked: root.videos.openSeries(seriesId)
                }
            }
            VideoGrid {
                id: filmGrid
                anchors.fill: parent
                visible: root.videos.view === VideoController.Films
                model: visible ? root.videos.videos : null
                delegate: VideoCard {
                    id: film
                    required property string videoId
                    required property url source
                    required property string details
                    required property string artworkKey
                    required property real durationMs
                    required property real positionMs
                    required property bool watched
                    readonly property bool started: positionMs > 0
                    width: filmGrid.cardWidth
                    height: filmGrid.cardHeight
                    artwork: root.library.artworkUrl(artworkKey)
                    subtitle: details
                    badge: started ? Theme.formatTime(positionMs) + " / " + Theme.formatTime(durationMs) : Theme.formatTime(durationMs)
                    progress: positionMs / Math.max(1, durationMs)
                    finished: watched && !started
                    onClicked: root.videos.open(source, title)
                    onMenuRequested: position => menu.openFor(film, position)
                }
            }
            ListView {
                id: list
                anchors.fill: parent
                visible: !root.showsGrid
                clip: true
                spacing: Theme.sm
                bottomMargin: Theme.lg
                boundsBehavior: Flickable.StopAtBounds
                T.ScrollBar.vertical: Scroller {}
                model: visible ? root.videos.videos : null

                section.property: "folder"
                section.delegate: Item {
                    id: folder
                    required property string section
                    // Counted again whenever the list changes.
                    readonly property int count: list.count >= 0 ? root.videos.countIn(section) : 0
                    width: list.width - Theme.md
                    height: 68
                    Column {
                        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; bottomMargin: Theme.xs }
                        Text {
                            text: folder.count === 1 ? qsTr("1 VIDEO") : qsTr("%1 VIDEOS").arg(folder.count)
                            font { family: Theme.mono; pixelSize: 11 }
                            color: Theme.accent
                        }
                        Text {
                            width: parent.width
                            text: folder.section.split("/").pop()
                            elide: Text.ElideRight
                            font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                            color: Theme.text
                        }
                    }
                }
                delegate: VideoRow {
                    id: row
                    width: list.width - Theme.md
                    artwork: root.library.artworkUrl(artworkKey)
                    onClicked: root.videos.open(source, title)
                    onMenuRequested: position => menu.openFor(row, position)
                }
            }
        }
        VideoMenu { id: menu; videos: root.videos }

        EmptyHint {
            id: hint
            readonly property bool narrowed: root.videos.searchText !== "" || root.videos.filter !== VideoController.All
            anchors.centerIn: parent
            visible: (root.videos.view === VideoController.Series ? seriesGrid : root.videos.view === VideoController.Films ? filmGrid : list).count === 0
            icon: "movie"
            title: root.videos.total === 0 ? (root.library.scanning ? qsTr("Looking for videos...") : qsTr("No videos yet"))
                 : narrowed ? qsTr("Nothing found")
                 : root.videos.view === VideoController.Series ? qsTr("No series recognized")
                 : root.videos.view === VideoController.Films ? qsTr("No films recognized") : qsTr("No other videos")
            text: root.videos.total === 0 ? qsTr("Add a folder, and the videos inside it appear here.")
                : narrowed ? qsTr("No video matches the search and filter.")
                : root.videos.view === VideoController.Series ? qsTr("Episodes are recognized by names such as \"Show S01E02.mkv\" or \"Show/Season 1/02.mkv\".")
                : root.videos.view === VideoController.Films ? qsTr("Films are recognized by names such as \"Metropolis (1927).mkv\", or by a folder named \"Films\" or \"Movies\".")
                : qsTr("All your videos are films or series.")
        }
        ActionButton {
            anchors { horizontalCenter: parent.horizontalCenter; top: hint.bottom; topMargin: Theme.md }
            visible: hint.visible && root.videos.total === 0
            large: true
            highlighted: true
            text: qsTr("Add Library Folder")
            icon.name: "create_new_folder"
            onClicked: root.addFolderRequested()
        }
    }
}
