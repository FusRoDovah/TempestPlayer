pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The music on the phone: songs, albums, artists, genres and playlists.
Item {
    id: root
    required property var library
    required property var playlists
    required property var player
    property string part: "songs"
    property bool groupOpen: false
    readonly property bool playlistOpen: part === "playlists" && playlists.openId !== ""
    readonly property bool isOpen: groupOpen || playlistOpen
    // As in LibraryController.View.
    readonly property var views: ({ artists: 0, albums: 1, genres: 2, songs: 3 })

    Component.onCompleted: library.view = views.songs

    function goBack(): bool {
        if (playlistOpen)
            playlists.close();
        else if (groupOpen)
            groupOpen = false;
        else
            return false;
        return true;
    }
    function showPart(name: string): void {
        part = name;
        groupOpen = false;
        playlists.close();
        search.clear();
        if (name !== "playlists")
            library.view = views[name];
    }
    function play(shuffle: bool): void {
        player.shuffle = shuffle;
        if (playlistOpen)
            playlists.play(shuffle ? -1 : 0);
        else
            library.play(shuffle ? -1 : 0);
    }
    function allIds(): var {
        if (!playlistOpen)
            return library.trackIds();
        const ids = [];
        for (let row = 0; row < playlists.tracks.rowCount(); ++row)
            ids.push(playlists.trackId(row));
        return ids;
    }

    component TrackList: ListView {
        id: tracks
        property bool numbered: false
        clip: true
        delegate: TrackRow {
            required property int index
            required property var model
            width: tracks.width
            title: tracks.numbered && model.trackNumber > 0 ? "%1. %2".arg(model.trackNumber).arg(model.title) : model.title
            details: [model.artist, tracks.numbered ? "" : model.album, Style.time(model.durationMs)].filter(part => part !== "").join(" · ")
            hasCover: !tracks.numbered
            cover: root.library.artworkUrl(model.artworkKey)
            current: model.trackId === root.player.trackId
            onClicked: root.playlistOpen ? root.playlists.play(index) : root.library.play(index)
            onMore: menu.ask(model.title, [model.trackId], root.playlistOpen && root.playlists.openId !== "favorites" && !root.playlists.openIsFolder ? index : -1)
        }
    }
    component PlayButtons: Row {
        spacing: 8
        BigButton { primary: true; symbol: "play_arrow"; text: qsTr("Play"); onClicked: root.play(false) }
        BigButton { symbol: "shuffle"; text: qsTr("Shuffle"); onClicked: root.play(true) }
    }

    ColumnLayout {
        anchors.fill: parent
        visible: !root.isOpen
        spacing: Style.gap
        ListView {
            Layout.fillWidth: true
            implicitHeight: 40
            orientation: ListView.Horizontal
            spacing: 8
            model: [{ text: qsTr("Songs"), value: "songs" }, { text: qsTr("Albums"), value: "albums" }, { text: qsTr("Artists"), value: "artists" },
                    { text: qsTr("Playlists"), value: "playlists" }, { text: qsTr("Genres"), value: "genres" }]
            delegate: AbstractButton {
                id: chip
                required property var modelData
                readonly property bool chosen: root.part === modelData.value
                height: 40
                width: chipText.implicitWidth + 28
                Accessible.name: modelData.text
                Accessible.checked: chosen
                background: Rectangle { radius: 20; color: chip.chosen ? Style.accent : Style.surface }
                contentItem: Item { AppText { id: chipText; anchors.centerIn: parent; text: chip.modelData.text; color: chip.chosen ? Style.textOnAccent : Style.text } }
                onClicked: root.showPart(modelData.value)
            }
        }
        Field {
            id: search
            visible: root.part !== "playlists"
            Layout.fillWidth: true
            placeholderText: qsTr("Search")
            EnterKey.type: Qt.EnterKeySearch
            onTextChanged: root.library.searchText = text
            onAccepted: { Qt.inputMethod.commit(); focus = false; }
        }
        PlayButtons { visible: root.part === "songs" && songs.count > 0 }
        TrackList { id: songs; visible: root.part === "songs"; Layout.fillWidth: true; Layout.fillHeight: true; model: visible ? root.library.tracks : null }
        GridView {
            id: groups
            readonly property int columns: Math.max(2, Math.floor(width / 180))
            visible: root.part === "albums" || root.part === "artists" || root.part === "genres"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.rightMargin: -Style.gap
            clip: true
            cellWidth: width / columns
            cellHeight: cellWidth - Style.gap + 46 + Style.gap
            model: visible ? root.library.groups : null
            delegate: Cover {
                required property var model
                width: groups.cellWidth - Style.gap
                ratio: 1
                symbol: root.part === "albums" ? "album" : root.part === "artists" ? "person" : "music_note"
                title: model.title
                details: model.subtitle || qsTr("%n track(s)", "", model.trackCount)
                cover: root.library.artworkUrl(model.artworkKey)
                onClicked: { root.library.select(model.groupId); root.groupOpen = true; }
            }
        }
        Flickable {
            visible: root.part === "playlists"
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: lists.implicitHeight + Style.gap
            clip: true
            Column {
                id: lists
                width: parent.width
                spacing: 8
                component Playlist: ListRow {
                    required property var model
                    width: lists.width
                    title: model.name
                    details: qsTr("%n track(s)", "", model.trackCount)
                    onClicked: root.playlists.open(model.playlistId)
                }
                ListRow { width: parent.width; title: qsTr("Favorites"); details: qsTr("%n track(s)", "", root.playlists.favoriteCount); onClicked: root.playlists.open("favorites") }
                Repeater { model: root.playlists.playlists; Playlist {} }
                Repeater { model: root.playlists.folderPlaylists; Playlist {} }
                AppText { width: parent.width; muted: true; text: qsTr("Hold a song and choose \"Add to a playlist\" to make a new one.") }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        visible: root.isOpen
        spacing: Style.gap
        RowLayout {
            spacing: Style.gap
            Rectangle {
                visible: root.groupOpen && image.status === Image.Ready
                implicitWidth: 110; implicitHeight: 110; radius: Style.radius
                color: Style.surface
                Image { id: image; anchors.fill: parent; source: root.groupOpen ? root.library.artworkUrl(root.library.selection.artworkKey ?? "") : ""; sourceSize: Qt.size(330, 330); fillMode: Image.PreserveAspectCrop; asynchronous: true }
            }
            ColumnLayout {
                AppText {
                    Layout.fillWidth: true
                    text: root.playlistOpen ? (root.playlists.openId === "favorites" ? qsTr("Favorites") : root.playlists.openName) : root.library.selection.title ?? ""
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    font { family: Style.headline; pixelSize: 21 }
                }
                AppText {
                    Layout.fillWidth: true
                    muted: true
                    text: root.playlistOpen ? qsTr("%n track(s)", "", opened.count)
                        : [root.library.selection.subtitle ?? "", root.library.selection.year > 0 ? root.library.selection.year : "", root.library.selection.quality ?? ""].filter(part => part !== "").join(" · ")
                }
            }
        }
        Row {
            spacing: 8
            visible: opened.count > 0
            PlayButtons {}
            BigButton { symbol: "more_vert"; Accessible.name: qsTr("More"); onClicked: menu.ask(root.playlistOpen ? root.playlists.openName : root.library.selection.title, root.allIds(), -1) }
            BigButton { visible: root.playlistOpen && root.playlists.openId !== "favorites" && !root.playlists.openIsFolder; symbol: "delete"; Accessible.name: qsTr("Delete this playlist"); onClicked: deleteSheet.open() }
        }
        BigButton { visible: opened.count === 0 && root.playlistOpen && root.playlists.openId !== "favorites" && !root.playlists.openIsFolder; symbol: "delete"; text: qsTr("Delete this playlist"); onClicked: deleteSheet.open() }
        AppText { visible: opened.count === 0; Layout.fillWidth: true; muted: true; text: qsTr("Nothing here yet. Hold a song to add it.") }
        TrackList {
            id: opened
            Layout.fillWidth: true
            Layout.fillHeight: true
            numbered: root.groupOpen && root.part === "albums"
            model: root.playlistOpen ? root.playlists.tracks : root.groupOpen ? root.library.tracks : null
        }
    }

    TrackMenu { id: menu; playlists: root.playlists }
    Sheet {
        id: deleteSheet
        title: qsTr("Delete \"%1\"?").arg(root.playlists.openName)
        AppText { width: parent.width; muted: true; text: qsTr("The songs themselves stay on your phone.") }
        BigButton { width: parent.width; symbol: "delete"; text: qsTr("Delete"); onClicked: { const id = root.playlists.openId; deleteSheet.close(); root.playlists.close(); root.playlists.remove(id); } }
    }
}
