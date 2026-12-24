pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

Item {
    id: root

    required property LibraryController library
    function focusSearch(): void {
        search.forceActiveFocus();
        search.selectAll();
    }
    required property PlaybackController player
    required property PlaylistController playlists
    signal addFolderRequested()
    signal menuRequested(var trackIds, point position)

    readonly property bool showsTracks: library.view === LibraryController.Tracks
    readonly property bool hasFolders: library.folders.length > 0
    readonly property bool isEmpty: showsTracks ? trackList.count === 0 : grid.count === 0
    readonly property bool isFiltered: library.searchText !== "" || library.format !== ""

    function groupDetails(subtitle: string, variousArtists: bool, year: int, trackCount: int): string {
        const parts = [];
        if (library.view === LibraryController.Albums)
            parts.push(variousArtists ? qsTr("Various Artists") : subtitle || qsTr("Unknown artist"));
        if (year > 0)
            parts.push(year);
        parts.push(trackCount === 1 ? qsTr("1 track") : qsTr("%1 tracks").arg(trackCount));
        return parts.join(" · ");
    }

    Connections {
        target: root.library
        function onFilterChanged() {
            search.text = root.library.searchText;
            formats.currentIndex = Math.max(0, formats.indexOfValue(root.library.format));
        }
    }

    // A click outside the search field gives the keyboard back to playback.
    PointHandler {
        onActiveChanged: {
            const p = search.mapFromItem(root, point.position);
            if (active && search.activeFocus && !search.contains(p))
                search.focus = false;
        }
    }

    Rectangle {
        id: header
        width: parent.width
        height: 64
        color: Theme.surfaceLowest
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: Theme.borderWidth; color: Theme.outlineVariant }

        SearchField {
            id: search
            objectName: "musicSearch"
            anchors { left: parent.left; leftMargin: Theme.lg; verticalCenter: parent.verticalCenter }
            width: Math.min(576, formats.x - x - Theme.md)
            placeholderText: qsTr("Search artists, albums, genres, or tracks...")
            onTextChanged: root.library.searchText = text
        }
        SelectBox {
            id: formats
            anchors { right: parent.right; rightMargin: Theme.lg; verticalCenter: parent.verticalCenter }
            Accessible.name: qsTr("Filter by format")
            textRole: "text"
            valueRole: "codec"
            model: [{ codec: "", text: qsTr("All Formats (%1)").arg(root.library.trackTotal) }].concat(
                root.library.formats.map(f => ({ codec: f.codec, text: f.codec + " (" + f.trackCount + ")" })))
            onModelChanged: currentIndex = Math.max(0, indexOfValue(root.library.format))
            onActivated: root.library.format = currentValue
        }
    }

    RowLayout {
        id: titleRow
        anchors { left: parent.left; right: parent.right; top: header.bottom; margins: Theme.lg }
        height: 32
        spacing: Theme.md

        Text {
            text: qsTr("Music Library")
            font { family: Theme.headline; pixelSize: 24; variableAxes: ({ "wght": 700 }); letterSpacing: -0.25 }
            color: Theme.text
        }
        Text {
            Layout.fillWidth: true
            visible: root.library.scanning && root.library.scanTotal > 0
            text: qsTr("Adding music: %1 of %2").arg(root.library.scanDone).arg(root.library.scanTotal)
            elide: Text.ElideRight
            font { family: Theme.mono; pixelSize: 11 }
            color: Theme.accent
        }
        Item { Layout.fillWidth: true }
        ZoomButtons { id: zoom; visible: !root.showsTracks; library: root.library }
        TabStrip {
            options: [
                { value: LibraryController.Artists, text: qsTr("Artists") },
                { value: LibraryController.Albums, text: qsTr("Albums") },
                { value: LibraryController.Genres, text: qsTr("Genres") },
                { value: LibraryController.Tracks, text: qsTr("Tracks") }
            ]
            current: root.library.view
            onSelected: value => root.library.view = value
        }
    }

    Item {
        id: content
        anchors { left: parent.left; right: parent.right; top: titleRow.bottom; bottom: parent.bottom; margins: Theme.lg }
        visible: !root.isEmpty

        GridView {
            id: grid
            readonly property int columns: Math.max(1, Math.floor(width / (290 * root.library.zoom)))

            visible: !root.showsTracks
            width: (parent.width - Theme.lg) * 7 / 12 + Theme.md
            height: parent.height
            clip: true
            cellWidth: Math.floor(width / columns)
            cellHeight: cellWidth + 46
            reuseItems: true
            boundsBehavior: Flickable.StopAtBounds
            T.ScrollBar.vertical: Scroller {}
            model: root.library.groups
            WheelHandler {
                acceptedModifiers: Qt.ControlModifier
                onWheel: event => zoom.zoomBy(event.angleDelta.y > 0 ? 0.25 : -0.25)
            }
            delegate: Item {
                id: cell
                required property string groupId
                required property string title
                required property string subtitle
                required property bool variousArtists
                required property string artworkKey
                required property int year
                required property int trackCount
                width: grid.cellWidth
                height: grid.cellHeight
                GroupCard {
                    width: parent.width - Theme.md
                    height: parent.height - Theme.md
                    title: cell.title
                    details: root.groupDetails(cell.subtitle, cell.variousArtists, cell.year, cell.trackCount)
                    artists: cell.variousArtists || cell.subtitle === "" ? [] : [cell.subtitle]
                    artwork: root.library.artworkUrl(cell.artworkKey)
                    placeholder: root.library.view === LibraryController.Artists ? "artist"
                               : root.library.view === LibraryController.Genres ? "graphic_eq" : "album"
                    current: root.library.selection.id === cell.groupId
                    onClicked: root.library.select(cell.groupId)
                }
            }
        }

        Rectangle {
            id: panel
            readonly property int coverSize: width < 300 ? 56 : 96
            visible: !root.showsTracks && root.library.selection.id !== undefined
            anchors { left: grid.right; leftMargin: Theme.sm; right: parent.right }
            height: Math.min(parent.height, heading.height + 36 + 2 * Theme.md + 2 * Theme.lg + trackColumn.contentHeight)
            radius: Theme.radiusLarge
            color: Theme.surface
            border.width: Theme.borderWidth
            border.color: Theme.outlineVariant

            ColumnLayout {
                anchors { fill: parent; margins: Theme.lg }
                spacing: Theme.md

                RowLayout {
                    id: heading
                    Layout.fillWidth: true
                    spacing: Theme.md
                    CoverArt {
                        implicitWidth: panel.coverSize; implicitHeight: panel.coverSize
                        radius: Theme.radiusLarge
                        border.width: Theme.borderWidth
                        border.color: Theme.accent
                        source: root.library.artworkUrl(root.library.selection.artworkKey ?? "")
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.xs
                        Text {
                            Layout.fillWidth: true
                            text: root.library.selection.quality ?? ""
                            elide: Text.ElideRight
                            font { family: Theme.mono; pixelSize: 11 }
                            color: Theme.accent
                        }
                        ArtistText {
                            Layout.fillWidth: true
                            plain: root.library.selection.title ?? ""
                            artists: root.library.view === LibraryController.Artists ? [plain] : []
                            restCursor: Qt.ArrowCursor
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                            color: Theme.text
                        }
                        ArtistText {
                            Layout.fillWidth: true
                            artists: root.library.selection.variousArtists || !root.library.selection.subtitle ? [] : [root.library.selection.subtitle]
                            restCursor: Qt.ArrowCursor
                            plain: {
                                const s = root.library.selection;
                                if (s.id === undefined)
                                    return "";
                                const minutes = Math.max(1, Math.round(s.durationMs / 60000));
                                return root.groupDetails(s.subtitle, s.variousArtists, s.year, s.trackCount)
                                    + " · " + qsTr("%1 min").arg(minutes);
                            }
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            font { family: Theme.body; pixelSize: 12 }
                            color: Theme.textMuted
                        }
                    }
                }
                Row {
                    spacing: Theme.sm
                    ActionButton {
                        large: true
                        primary: true
                        text: root.library.view === LibraryController.Albums ? qsTr("Play Album") : qsTr("Play All")
                        icon.name: "play_arrow"
                        onClicked: root.library.play(-1)
                    }
                    ActionButton {
                        large: true
                        visible: panel.width >= 300
                        text: qsTr("Queue All")
                        icon.name: "playlist_add"
                        onClicked: root.playlists.enqueue(root.library.trackIds(), false)
                    }
                    SquareButton {
                        visible: root.library.view === LibraryController.Artists
                        implicitWidth: 36; implicitHeight: 36
                        label: qsTr("Open artist page")
                        icon.name: "open_in_full"
                        onClicked: Links.artistRequested(root.library.selection.title)
                    }
                    SquareButton {
                        id: menuButton
                        implicitWidth: 36; implicitHeight: 36
                        label: qsTr("More")
                        icon.name: "more_vert"
                        onClicked: root.menuRequested(root.library.trackIds(), menuButton.mapToItem(null, 0, menuButton.height))
                    }
                }
                ListView {
                    id: trackColumn
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    T.ScrollBar.vertical: Scroller {}
                    model: root.showsTracks ? null : root.library.tracks
                    delegate: TrackRow {
                        width: trackColumn.width - (trackColumn.contentHeight > trackColumn.height ? Theme.sm : 0)
                        current: root.player.trackId === trackId
                        onClicked: root.library.play(index)
                        onMenuRequested: position => root.menuRequested([trackId], position)
                    }
                }
            }
        }

        ListView {
            id: trackList
            anchors.fill: parent
            visible: root.showsTracks
            clip: true
            reuseItems: true
            boundsBehavior: Flickable.StopAtBounds
            T.ScrollBar.vertical: Scroller {}
            model: root.showsTracks ? root.library.tracks : null
            delegate: TrackRow {
                width: ListView.view.width - Theme.md
                wide: true
                current: root.player.trackId === trackId
                onClicked: root.library.play(index)
                onMenuRequested: position => root.menuRequested([trackId], position)
            }
        }
    }

    Column {
        anchors.centerIn: content
        width: Math.min(440, content.width)
        visible: root.library.ready && root.isEmpty
        spacing: Theme.md

        Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            name: root.isFiltered ? "search_off" : "library_music"
            size: 48
            color: Theme.accent
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: root.isFiltered ? qsTr("Nothing matches your search")
                : !root.hasFolders ? qsTr("Where is your music?")
                : root.library.scanning ? qsTr("Looking for music...") : qsTr("No music found")
            font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
            color: Theme.text
        }
        Text {
            width: parent.width
            visible: !root.isFiltered && !root.library.scanning
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: root.hasFolders ? qsTr("Your folders contain no FLAC, MP3, WAV, M4A, AAC, Opus or Ogg files.")
                                  : qsTr("Choose a folder. TempestPlayer lists what is in it and never moves or changes your files.")
            font { family: Theme.body; pixelSize: 14 }
            color: Theme.textMuted
        }
        ActionButton {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: !root.isFiltered && !root.library.scanning
            large: true
            highlighted: true
            text: qsTr("Add Music Folder")
            icon.name: "create_new_folder"
            onClicked: root.addFolderRequested()
        }
    }
}
