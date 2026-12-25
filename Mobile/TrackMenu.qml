pragma ComponentBehavior: Bound
import QtQuick

// What can be done with one or more tracks.
Sheet {
    id: root
    required property var playlists
    property var trackIds: []
    property int playlistRow: -1 ///< In the open playlist, to take it out there.
    property bool choosing: false ///< A playlist to add to.
    readonly property bool isFavorite: playlists.favoritesRevision >= 0 && trackIds.length === 1 && playlists.isFavorite(trackIds[0])

    function ask(name: string, ids: var, row: int): void {
        title = name;
        trackIds = ids;
        playlistRow = row;
        choosing = false;
        open();
    }

    component Entry: BigButton { width: parent?.width ?? 0 }

    Entry { visible: !root.choosing; symbol: "playlist_play"; text: qsTr("Play next"); onClicked: { root.close(); root.playlists.enqueue(root.trackIds, true); } }
    Entry { visible: !root.choosing; symbol: "queue_music"; text: qsTr("Add to queue"); onClicked: { root.close(); root.playlists.enqueue(root.trackIds, false); } }
    Entry {
        visible: !root.choosing && root.trackIds.length === 1
        symbol: root.isFavorite ? "heart_minus" : "favorite"
        text: root.isFavorite ? qsTr("Remove from Favorites") : qsTr("Add to Favorites")
        onClicked: { root.close(); root.playlists.setFavorite(root.trackIds[0], !root.isFavorite); }
    }
    Entry { visible: !root.choosing; symbol: "playlist_add"; text: qsTr("Add to a playlist"); onClicked: root.choosing = true }
    Entry { visible: !root.choosing && root.playlistRow >= 0; symbol: "delete"; text: qsTr("Remove from this playlist"); onClicked: { root.close(); root.playlists.removeRow(root.playlistRow); } }

    Repeater {
        model: root.choosing ? root.playlists.playlists : null
        ListRow {
            required property var model
            width: parent?.width ?? 0
            fill: Style.surfaceHigh
            title: model.name
            details: qsTr("%n track(s)", "", model.trackCount)
            onClicked: { root.close(); root.playlists.addTracks(model.playlistId, root.trackIds); }
        }
    }
    Field {
        id: newName
        visible: root.choosing
        width: parent.width
        placeholderText: qsTr("New playlist")
        onVisibleChanged: clear()
        onAccepted: {
            Qt.inputMethod.commit();
            if (text.trim() === "")
                return;
            root.playlists.create(text.trim(), root.trackIds);
            root.close();
        }
    }
    BigButton { visible: root.choosing; enabled: newName.text.trim() !== ""; text: qsTr("Create"); primary: true; onClicked: newName.accepted() }
}
