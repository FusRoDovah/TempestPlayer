pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts

Item {
    id: root

    required property PlaylistController playlists
    required property LibraryController library
    required property PlaybackController player
    required property NameDialog nameDialog
    required property ConfirmDialog confirmDialog
    signal menuRequested(var trackIds, point position)

    readonly property bool isOpen: playlists.openId !== ""
    readonly property bool showsFavorites: playlists.openId === "favorites"

    function trackCount(count: int): string {
        return count === 1 ? qsTr("1 track") : qsTr("%1 tracks").arg(count);
    }
    function duration(milliseconds: real): string {
        const minutes = Math.round(milliseconds / 60000);
        return minutes >= 60 ? qsTr("%1 h %2 min").arg(Math.floor(minutes / 60)).arg(minutes % 60) : qsTr("%1 min").arg(minutes);
    }

    // All playlists
    Item {
        anchors.fill: parent
        visible: !root.isOpen

        PageHeader {
            id: header
            width: parent.width
            title: qsTr("Playlists & Favorites")
            ZoomButtons { id: listZoom; anchors.verticalCenter: parent.verticalCenter; library: root.library }
            ActionButton { large: true; text: qsTr("Import"); icon.name: "file_open"; onClicked: importDialog.open() }
            ActionButton {
                large: true
                primary: true
                text: qsTr("Create Playlist")
                icon.name: "add"
                onClicked: root.nameDialog.ask(qsTr("New playlist"), qsTr("Create"), "", name => root.playlists.create(name))
            }
        }
        CardList {
            id: list
            anchors { left: parent.left; top: header.bottom; bottom: parent.bottom; margins: Theme.lg }
            width: Math.min(1024, parent.width - 2 * Theme.lg)
            model: root.playlists.playlists
            WheelHandler {
                acceptedModifiers: Qt.ControlModifier
                onWheel: event => listZoom.zoomBy(event.angleDelta.y > 0 ? 0.25 : -0.25)
            }
            header: Rectangle {
                width: list.width - Theme.md
                height: 104 + Theme.lg
                color: "transparent"
                Rectangle {
                    width: parent.width
                    height: 104
                    radius: Theme.radiusLarge
                    color: Theme.surface
                    border.width: Theme.borderWidth
                    border.color: Theme.accent
                    RowLayout {
                        anchors { fill: parent; margins: Theme.lg }
                        spacing: Theme.md
                        Rectangle {
                            implicitWidth: 56; implicitHeight: 56
                            radius: Theme.radiusLarge
                            color: Theme.selected
                            Icon { anchors.centerIn: parent; name: "favorite"; filled: true; size: 24; color: Theme.accent }
                        }
                        Column {
                            Layout.fillWidth: true
                            spacing: 2
                            Text {
                                text: qsTr("Favorites")
                                font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                                color: Theme.text
                            }
                            Text {
                                text: root.trackCount(root.playlists.favoriteCount)
                                font { family: Theme.body; pixelSize: 12 }
                                color: Theme.textMuted
                            }
                        }
                        ActionButton { large: true; text: qsTr("Open"); onClicked: root.playlists.open("favorites") }
                    }
                }
            }
            delegate: CardRow {
                id: card
                required property int index
                required property string playlistId
                required property string name
                required property string codec
                required property int trackCount
                required property real durationMs

                width: list.width - Theme.md
                zoom: root.library.zoom
                title: name
                details: [root.trackCount(trackCount)].concat(trackCount > 0 ? [root.duration(durationMs)] : [],
                                                             codec !== "" ? [codec] : []).join(" · ")
                iconName: "queue_music"
                position: index
                total: list.count
                removeIcon: "delete"
                removeLabel: qsTr("Delete playlist")
                onClicked: root.playlists.open(playlistId)
                onMoveRequested: to => root.playlists.move(index, to)
                onRemoveRequested: root.confirmDialog.ask(
                    qsTr("Delete \"%1\"?").arg(name), qsTr("The playlist is deleted. Your music files stay where they are."),
                    qsTr("Delete"), () => root.playlists.remove(card.playlistId))
                ActionButton {
                    implicitHeight: 32
                    text: qsTr("Rename")
                    onClicked: root.nameDialog.ask(qsTr("Rename playlist"), qsTr("Rename"), card.name,
                                                   name => root.playlists.rename(card.playlistId, name))
                }
            }
            // Playlists TempestDL downloaded into folders; they follow the folders.
            footer: Column {
                width: list.width - Theme.md
                topPadding: folderRepeater.count > 0 ? Theme.lg : 0
                spacing: Theme.sm
                Text {
                    visible: folderRepeater.count > 0
                    text: qsTr("FROM TEMPESTDL")
                    font { family: Theme.mono; pixelSize: 11 }
                    color: Theme.accent
                }
                Repeater {
                    id: folderRepeater
                    model: root.playlists.folderPlaylists
                    delegate: CardRow {
                        required property int index
                        required property string playlistId
                        required property string name
                        required property string codec
                        required property int trackCount
                        required property real durationMs
                        width: parent.width
                        zoom: root.library.zoom
                        title: name
                        details: [root.trackCount(trackCount), root.duration(durationMs)].concat(codec !== "" ? [codec] : []).join(" · ")
                        iconName: "folder_special"
                        reorderable: false
                        removable: false
                        position: index
                        total: folderRepeater.count
                        onClicked: root.playlists.open(playlistId)
                    }
                }
            }
        }
    }

    // The open one
    Item {
        anchors.fill: parent
        visible: root.isOpen

        PageHeader {
            id: openHeader
            width: parent.width
            canGoBack: true
            onBackRequested: root.playlists.close()
            title: root.playlists.openName
            details: root.trackCount(tracks.count)
            ZoomButtons { id: trackZoom; anchors.verticalCenter: parent.verticalCenter; library: root.library }
            ActionButton { large: true; enabled: tracks.count > 0; text: qsTr("Export"); icon.name: "save"; onClicked: exportDialog.open() }
            ActionButton {
                large: true
                primary: true
                enabled: tracks.count > 0
                text: qsTr("Play")
                icon.name: "play_arrow"
                onClicked: root.playlists.play(-1)
            }
        }
        CardList {
            id: tracks
            anchors { left: parent.left; top: openHeader.bottom; bottom: parent.bottom; margins: Theme.lg }
            width: Math.min(1024, parent.width - 2 * Theme.lg)
            model: root.playlists.tracks
            WheelHandler {
                acceptedModifiers: Qt.ControlModifier
                onWheel: event => trackZoom.zoomBy(event.angleDelta.y > 0 ? 0.25 : -0.25)
            }
            delegate: CardRow {
                id: track
                required property int index
                required property string trackId
                required property string artist
                required artists
                required property string album
                required property string artworkKey
                required property real durationMs

                width: tracks.width - Theme.md
                zoom: root.library.zoom
                details: [artist, album].filter(part => part !== "").join(" · ")
                trailing: Theme.formatTime(durationMs)
                iconName: "music_note"
                artwork: root.library.artworkUrl(artworkKey)
                current: root.player.trackId === trackId
                reorderable: !root.showsFavorites && !root.playlists.openIsFolder
                removable: !root.playlists.openIsFolder
                position: index
                total: tracks.count
                removeIcon: root.showsFavorites ? "heart_minus" : "close"
                removeLabel: root.showsFavorites ? qsTr("Remove from favorites") : qsTr("Remove from playlist")
                onClicked: root.playlists.play(index)
                onMoveRequested: to => root.playlists.moveRow(index, to)
                onRemoveRequested: root.playlists.removeRow(index)
                SquareButton {
                    id: more
                    label: qsTr("More")
                    icon.name: "more_vert"
                    onClicked: root.menuRequested([track.trackId], more.mapToItem(null, 0, more.height))
                }
            }
        }
        EmptyHint {
            anchors.centerIn: parent
            visible: tracks.count === 0
            icon: root.showsFavorites ? "favorite" : "queue_music"
            title: root.showsFavorites ? qsTr("No favorites yet") : qsTr("This playlist is empty")
            text: root.showsFavorites ? qsTr("Use the heart next to the playing track, or right-click a track in your music.")
                                      : qsTr("Right-click a track in your music and choose \"Add to Playlist\".")
        }
    }

    FileDialog {
        id: importDialog
        title: qsTr("Import a playlist")
        nameFilters: [qsTr("Playlists") + " (*.m3u *.m3u8)"]
        onAccepted: root.playlists.importFrom(selectedFile)
    }
    FileDialog {
        id: exportDialog
        title: qsTr("Export the playlist")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "m3u8"
        nameFilters: [qsTr("Playlists") + " (*.m3u8)"]
        onAccepted: root.playlists.exportTo(selectedFile)
    }
}
