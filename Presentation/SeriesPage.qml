pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// One series: its seasons, and the episodes of one of them.
Item {
    id: root

    required property SeriesController series
    required property VideoController videos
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
            topPadding: Theme.lg
            bottomPadding: Theme.md
            spacing: Theme.lg

            RowLayout {
                width: parent.width
                spacing: Theme.lg
                CoverArt {
                    implicitWidth: 240; implicitHeight: 135
                    radius: Theme.radiusLarge
                    border.color: Theme.accent
                    placeholder: "movie"
                    source: root.library.artworkUrl(root.series.artworkKey)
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
                               qsTr("%1 watched").arg(root.series.watchedCount)].join(" · ")
                        font { family: Theme.body; pixelSize: 14 }
                        color: Theme.textMuted
                    }
                    Row {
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
                    }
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
}
