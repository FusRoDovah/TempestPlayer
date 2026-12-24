pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

// What can be done with one or more library tracks.
T.Popup {
    id: root

    required property PlaylistController playlists
    property var trackIds: []
    property bool choosingPlaylist: false
    readonly property bool isFavorite: playlists.favoritesRevision >= 0 && trackIds.length === 1
                                       && playlists.isFavorite(trackIds[0])
    signal newPlaylistRequested(var trackIds)
    signal editRequested(var trackIds)

    /// Opens at a position in the window.
    function openFor(trackIds: var, position: point): void {
        root.trackIds = trackIds;
        choosingPlaylist = false;
        open();
        x = Math.min(position.x, parent.width - width - Theme.sm);
        y = Math.min(position.y, parent.height - height - Theme.sm);
    }

    parent: T.Overlay.overlay
    width: 240
    height: implicitContentHeight + 2 * padding
    padding: Theme.xs
    focus: true
    background: Rectangle { radius: Theme.radius; color: Theme.surfaceHigh; border.width: Theme.borderWidth; border.color: Theme.outlineVariant }

    contentItem: Column {
        MenuEntry {
            visible: !root.choosingPlaylist
            text: qsTr("Play Next"); icon.name: "playlist_play"
            onClicked: { root.playlists.enqueue(root.trackIds, true); root.close(); }
        }
        MenuEntry {
            visible: !root.choosingPlaylist
            text: qsTr("Add to Queue"); icon.name: "queue_music"
            onClicked: { root.playlists.enqueue(root.trackIds, false); root.close(); }
        }
        MenuEntry {
            visible: !root.choosingPlaylist
            text: qsTr("Add to Playlist..."); icon.name: "playlist_add"
            onClicked: root.choosingPlaylist = true
        }
        MenuEntry {
            visible: !root.choosingPlaylist && root.trackIds.length === 1
            text: root.isFavorite ? qsTr("Remove from Favorites") : qsTr("Add to Favorites")
            icon.name: root.isFavorite ? "heart_minus" : "favorite"
            onClicked: { root.playlists.setFavorite(root.trackIds[0], !root.isFavorite); root.close(); }
        }
        MenuEntry {
            visible: !root.choosingPlaylist
            text: qsTr("Edit Tags..."); icon.name: "edit"
            onClicked: { root.close(); root.editRequested(root.trackIds); }
        }
        MenuEntry {
            visible: root.choosingPlaylist
            text: qsTr("New Playlist..."); icon.name: "add"
            onClicked: { root.close(); root.newPlaylistRequested(root.trackIds); }
        }
        ListView {
            visible: root.choosingPlaylist
            width: parent.width
            height: visible ? Math.min(contentHeight, 256) : 0
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            T.ScrollBar.vertical: Scroller {}
            model: root.playlists.playlists
            delegate: MenuEntry {
                required property string playlistId
                required property string name
                width: ListView.view.width
                text: name; icon.name: "queue_music"
                onClicked: { root.playlists.addTracks(playlistId, root.trackIds); root.close(); }
            }
        }
    }
}
