pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Everything the library has by one artist: the albums and all songs.
Item {
    id: root

    required property ArtistController artist
    required property LibraryController library
    required property PlaybackController player
    required property PlaylistController playlists
    signal backRequested()
    signal albumRequested(string albumId)
    signal menuRequested(var trackIds, point position)

    PageHeader {
        id: header
        width: parent.width
        title: qsTr("Artist")
        canGoBack: true
        onBackRequested: root.backRequested()
    }
    ListView {
        id: list
        // The header grows while the albums appear, so the top moves.
        property bool opening: false
        onOriginYChanged: if (opening) positionViewAtBeginning()
        onContentHeightChanged: if (opening) positionViewAtBeginning()
        onMovementStarted: opening = false
        onHeightChanged: opening = false
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom; leftMargin: Theme.lg; rightMargin: Theme.sm }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}
        model: root.artist.tracks
        delegate: TrackRow {
            width: list.width - Theme.md
            wide: true
            current: root.player.trackId === trackId
            onClicked: root.artist.play(index)
            onMenuRequested: position => root.menuRequested([trackId], position)
        }
        footer: Item { width: 1; height: Theme.lg }
        header: Column {
            width: list.width - Theme.md
            topPadding: Theme.lg
            bottomPadding: Theme.sm
            spacing: Theme.lg

            RowLayout {
                width: parent.width
                spacing: Theme.lg
                CoverArt {
                    implicitWidth: 144; implicitHeight: 144
                    radius: Theme.radiusLarge
                    border.width: Theme.borderWidth
                    border.color: Theme.accent
                    placeholder: "person"
                    source: root.library.artworkUrl(root.artist.artworkKey)
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.sm
                    Text {
                        Layout.fillWidth: true
                        text: root.artist.name
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        font { family: Theme.headline; pixelSize: 32; variableAxes: ({ "wght": 700 }) }
                        color: Theme.text
                    }
                    Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: [list.count === 1 ? qsTr("1 song") : qsTr("%1 songs").arg(list.count),
                               albums.count === 1 ? qsTr("1 album") : qsTr("%1 albums").arg(albums.count),
                               Theme.formatDuration(root.artist.durationMs)].join(" · ")
                        font { family: Theme.body; pixelSize: 14 }
                        color: Theme.textMuted
                    }
                    Row {
                        spacing: Theme.sm
                        ActionButton {
                            large: true
                            primary: true
                            text: qsTr("Play All")
                            icon.name: "play_arrow"
                            onClicked: root.artist.play(-1)
                        }
                        ActionButton {
                            large: true
                            text: qsTr("Queue All")
                            icon.name: "playlist_add"
                            onClicked: root.playlists.enqueue(root.artist.trackIds(), false)
                        }
                        SquareButton {
                            id: more
                            implicitWidth: 36; implicitHeight: 36
                            label: qsTr("More")
                            icon.name: "more_vert"
                            onClicked: root.menuRequested(root.artist.trackIds(), more.mapToItem(null, 0, more.height))
                        }
                    }
                }
            }
            Text {
                visible: albums.count > 0
                text: qsTr("Albums")
                font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                color: Theme.text
            }
            Grid {
                id: grid
                visible: albums.count > 0
                width: parent.width
                columns: Math.max(3, Math.floor(width / 190))
                spacing: Theme.md
                Repeater {
                    id: albums
                    model: root.artist.albums
                    GroupCard {
                        required property string groupId
                        required property string subtitle
                        required property bool variousArtists
                        required property int year
                        required property int trackCount
                        required property string artworkKey
                        width: (grid.width - (grid.columns - 1) * grid.spacing) / grid.columns
                        height: width + 46
                        details: [variousArtists ? qsTr("Various Artists") : subtitle.toLowerCase() === root.artist.name.toLowerCase() ? "" : subtitle,
                                  year > 0 ? year : "",
                                  trackCount === 1 ? qsTr("1 track") : qsTr("%1 tracks").arg(trackCount)].filter(part => part !== "").join(" · ")
                        artists: variousArtists ? [] : [subtitle]
                        artwork: root.library.artworkUrl(artworkKey)
                        onClicked: root.albumRequested(groupId)
                    }
                }
            }
            Text {
                text: qsTr("Songs")
                font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                color: Theme.text
            }
        }
    }
    Connections {
        target: root.artist
        function onOpened() {
            list.opening = true;
            list.positionViewAtBeginning();
        }
    }
}
