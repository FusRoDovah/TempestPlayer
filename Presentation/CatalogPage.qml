pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Browse Online: what an installed extension lists: first many titles, then one with its
// episodes and their streams. "My Titles" keeps series being watched and
// favorites across all plugins.
Item {
    id: root

    required property ExtensionController extensions
    required property CastController cast
    required property RelatedController related
    required property AnimeController anime
    required property AnimeSyncController animeSync
    signal extensionsRequested()
    signal accountRequested()

    readonly property var item: extensions.item ?? null
    /// Beside the episodes: "streams", "cast" or "related".
    property string side: "streams"
    readonly property bool canBeRelated: item?.mayBeAnime ?? false
    onItemChanged: if (item === null) side = "streams"
    /// Looks for a title in the chosen source, or else in the first one.
    function find(title: string): void {
        view = "browse";
        if (extensions.sourceId === "")
            extensions.openSource(extensions.sources[0].value);
        search.text = title;
        extensions.show(ExtensionController.Search, title);
    }
    /// "browse" or "saved".
    property string view: "browse"
    readonly property bool hasSaved: extensions.watching.length > 0 || extensions.favorites.length > 0
    /// Whether a plugin keeps titles here; see the Plugins page.
    readonly property bool canSave: extensions.continueWatchingOn || extensions.favoritesOn
    onCanSaveChanged: if (!canSave) view = "browse"

    onVisibleChanged: {
        if (visible && extensions.sourceId === "" && extensions.sources.length > 0)
            extensions.openSource(extensions.sources[0].value);
    }
    Component.onCompleted: if (hasSaved || !canSave) view = hasSaved ? "saved" : "browse"

    PageHeader {
        id: header
        width: parent.width
        icon: root.item ? "" : "travel_explore"
        title: root.item ? root.extensions.sourceName : qsTr("Browse Online")
        canGoBack: root.item !== null
        onBackRequested: root.extensions.closeItem()
        TabStrip {
            objectName: "catalogView"
            visible: root.item === null && root.canSave
            implicitHeight: 36
            options: [{ value: "saved", text: qsTr("My Titles") }, { value: "browse", text: qsTr("Browse") }]
            current: root.view
            onSelected: value => root.view = value
        }
        OptionBox {
            visible: root.extensions.sources.length > 0 && root.item === null && root.view === "browse"
            width: 220
            height: 36
            options: root.extensions.sources
            current: root.extensions.sourceId
            Accessible.name: qsTr("Extension")
            onSelected: value => root.extensions.openSource(value)
        }
        SquareButton {
            // Stremio addons have no settings here; they have their Configure page.
            visible: root.extensions.sourceId !== "" && !root.extensions.sourceId.startsWith("stremio:") && root.item === null && root.view === "browse"
            implicitWidth: 36; implicitHeight: 36
            label: qsTr("Settings of this extension")
            icon.name: "tune"
            onClicked: optionsDialog.open()
        }
    }
    AnimeListDialog {
        id: listDialog
        anime: root.anime
        animeSync: root.animeSync
        onAccountRequested: root.accountRequested()
    }
    ExtensionOptions { id: optionsDialog; objectName: "extensionOptions"; extensions: root.extensions }

    // --- All titles ---
    Item {
        id: overview
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        visible: root.item === null && root.view === "browse" && root.extensions.sourceId !== ""

        RowLayout {
            id: tools
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.lg }
            spacing: Theme.sm
            SearchField {
                id: search
                Layout.fillWidth: true
                Layout.maximumWidth: 480
                implicitHeight: 36
                placeholderText: qsTr("Search %1...").arg(root.extensions.sourceName)
                onAccepted: root.extensions.show(ExtensionController.Search, text)
            }
            Item { Layout.fillWidth: true }
            TabStrip {
                options: [{ value: ExtensionController.Popular, text: qsTr("Popular") }]
                    .concat(root.extensions.hasLatest ? [{ value: ExtensionController.Latest, text: qsTr("Latest") }] : [])
                current: root.extensions.listing
                onSelected: value => {
                    search.text = "";
                    root.extensions.show(value);
                }
            }
        }
        Connections {
            target: root.extensions
            function onSourceChanged() {
                if (root.extensions.query === "")
                    search.text = "";
            }
        }

        GridView {
            id: grid
            readonly property int columns: Math.max(2, Math.floor(width / 180))
            anchors { left: parent.left; right: parent.right; top: tools.bottom; bottom: parent.bottom; topMargin: Theme.md; leftMargin: Theme.lg; rightMargin: Theme.sm }
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            T.ScrollBar.vertical: Scroller {}
            cellWidth: Math.floor(width / columns)
            cellHeight: Math.round((cellWidth - Theme.md) * 1.45) + 60
            model: root.extensions.results
            onAtYEndChanged: if (atYEnd && count > 0) root.extensions.loadMore()
            onCountChanged: if (count > 0 && contentHeight < height) Qt.callLater(root.extensions.loadMore)
            footer: Item {
                width: grid.width
                height: 48
                Text {
                    anchors.centerIn: parent
                    visible: root.extensions.loading && grid.count > 0
                    text: qsTr("Loading more...")
                    font { family: Theme.mono; pixelSize: 12 }
                    color: Theme.accent
                }
            }
            delegate: T.AbstractButton {
                id: card
                required property int index
                required property string title
                required property string cover
                width: grid.cellWidth - Theme.md
                height: grid.cellHeight - Theme.md
                focusPolicy: Qt.TabFocus
                Accessible.name: title
                onClicked: root.extensions.openItem(index)
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                CoverArt {
                    id: poster
                    width: parent.width
                    height: parent.height - 44
                    placeholder: "movie"
                    source: card.cover
                    border.width: Theme.borderWidth
                    border.color: card.hovered || card.visualFocus ? Theme.accent : Theme.outlineVariant
                }
                Text {
                    anchors { left: parent.left; right: parent.right; top: poster.bottom; topMargin: Theme.xs }
                    text: card.title
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    font { family: Theme.body; pixelSize: 13; weight: Font.Medium }
                    color: Theme.text
                }
            }
        }
        EmptyHint {
            id: emptyHint
            anchors.centerIn: grid
            visible: grid.count === 0
            icon: root.extensions.resultsError !== "" ? "error" : root.extensions.loading ? "hourglass_top" : "search_off"
            title: root.extensions.resultsError !== "" ? qsTr("The extension reported a problem") : root.extensions.loading ? qsTr("Loading...") : qsTr("Nothing found")
            text: root.extensions.resultsError
        }
        ActionButton {
            anchors { horizontalCenter: grid.horizontalCenter; top: emptyHint.bottom; topMargin: Theme.md }
            visible: emptyHint.visible && root.extensions.resultsError !== ""
            large: true
            text: qsTr("Try Again")
            icon.name: "refresh"
            onClicked: root.extensions.show(root.extensions.listing, root.extensions.query)
        }
    }

    // --- One title ---
    Item {
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom; margins: Theme.lg }
        visible: root.item !== null

        RowLayout {
            id: about
            width: parent.width
            height: 208
            spacing: Theme.lg
            CoverArt {
                implicitWidth: 144; implicitHeight: 208
                placeholder: "movie"
                source: root.item?.cover ?? ""
            }
            ColumnLayout {
                Layout.fillHeight: true
                spacing: Theme.sm
                Text {
                    Layout.fillWidth: true
                    text: root.item?.title ?? ""
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    font { family: Theme.headline; pixelSize: 24; variableAxes: ({ "wght": 700 }) }
                    color: Theme.text
                }
                Text {
                    Layout.fillWidth: true
                    visible: text !== ""
                    text: [root.item?.status ?? "", root.item?.author ?? "", (root.item?.genres ?? []).join(", ")].filter(part => part !== "").join(" · ")
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font { family: Theme.mono; pixelSize: 12 }
                    color: Theme.accent
                }
                Flickable {
                    id: description
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contentHeight: descriptionText.height
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    T.ScrollBar.vertical: Scroller {}
                    Text {
                        id: descriptionText
                        width: description.width - Theme.md
                        text: root.item?.loading ? qsTr("Loading...") : root.item?.error ? root.item.error : root.item?.description ?? ""
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font { family: Theme.body; pixelSize: 14 }
                        color: root.item?.error ? Theme.danger : Theme.textMuted
                    }
                }
                RowLayout {
                    spacing: Theme.sm
                    ActionButton {
                        objectName: "favoriteButton"
                        visible: root.extensions.favoritesOn
                        text: root.extensions.favorite ? qsTr("In Favorites") : qsTr("Add to Favorites")
                        icon.name: "favorite"
                        active: root.extensions.favorite
                        onClicked: root.extensions.toggleFavorite()
                    }
                    ActionButton {
                        objectName: "anilistStatus"
                        visible: root.item?.loading === false && root.item.mayBeAnime
                        text: qsTr("AniList Status...")
                        icon.name: "playlist_add_check"
                        onClicked: listDialog.ask(root.item?.title ?? "")
                    }
                }
            }
        }

        RowLayout {
            anchors { left: parent.left; right: parent.right; top: about.bottom; bottom: parent.bottom; topMargin: Theme.lg }
            spacing: Theme.lg

            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                spacing: Theme.sm
                RowLayout {
                    Layout.rightMargin: Theme.md
                    Text {
                        Layout.fillWidth: true
                        text: episodeList.count === 1 ? qsTr("1 episode") : qsTr("%1 episodes").arg(episodeList.count)
                        font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                        color: Theme.text
                    }
                    OptionBox {
                        objectName: "seasonBox"
                        visible: options.length > 0
                        width: 150
                        height: 32
                        options: root.extensions.seasons
                        current: root.extensions.season
                        Accessible.name: qsTr("Season")
                        onSelected: value => root.extensions.season = value
                    }
                    ActionButton {
                        objectName: "episodeOrder"
                        visible: episodeList.count > 1
                        text: root.extensions.newestFirst ? qsTr("Newest First") : qsTr("Oldest First")
                        icon.name: "swap_vert"
                        onClicked: root.extensions.newestFirst = !root.extensions.newestFirst
                    }
                }
                ListView {
                    id: episodeList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: Theme.xs
                    boundsBehavior: Flickable.StopAtBounds
                    T.ScrollBar.vertical: Scroller {}
                    model: root.extensions.shownEpisodes
                    delegate: ListEntry {
                        required property var modelData
                        width: episodeList.width - Theme.md
                        text: modelData.title
                        details: modelData.details
                        current: root.extensions.episode === modelData.row
                        onClicked: {
                            root.side = "streams";
                            root.extensions.openEpisode(modelData.row);
                        }
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                spacing: Theme.sm
                TabStrip {
                    objectName: "besideEpisodes"
                    options: [{ value: "streams", text: qsTr("Streams") }, { value: "cast", text: qsTr("Cast") }]
                        .concat(root.canBeRelated ? [{ value: "related", text: qsTr("Related") }] : [])
                    current: root.side
                    implicitHeight: 32
                    onSelected: value => {
                        root.side = value;
                        if (value === "cast")
                            root.cast.load();
                        else if (value === "related")
                            root.related.load();
                    }
                }
                CastList {
                    visible: root.side === "cast"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    cast: root.cast
                }
                RelatedList {
                    visible: root.side === "related"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    related: root.related
                    onSearchRequested: title => root.find(title)
                }
                Text {
                    Layout.fillWidth: true
                    visible: text !== "" && root.side === "streams"
                    text: root.extensions.streamsError !== "" ? root.extensions.streamsError
                        : root.extensions.streamsLoading ? qsTr("Looking for streams...")
                        : root.extensions.episode < 0 && episodeList.count > 0 ? qsTr("Choose an episode.") : ""
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    font { family: Theme.body; pixelSize: 14 }
                    color: root.extensions.streamsError !== "" ? Theme.danger : Theme.textMuted
                }
                ListView {
                    id: streamList
                    visible: root.side === "streams"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: Theme.xs
                    boundsBehavior: Flickable.StopAtBounds
                    T.ScrollBar.vertical: Scroller {}
                    model: root.extensions.streams
                    delegate: ListEntry {
                        required property int index
                        required property var modelData
                        width: streamList.width - Theme.md
                        text: modelData.title
                        details: modelData.details
                        iconName: "play_arrow"
                        onClicked: root.extensions.play(index)
                    }
                }
            }
        }
    }

    // --- My Titles ---
    Flickable {
        id: saved
        objectName: "savedTitles"
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom; leftMargin: Theme.lg; rightMargin: Theme.sm; topMargin: Theme.lg }
        visible: root.item === null && root.view === "saved"
        contentHeight: savedColumn.height + Theme.lg
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}

        Column {
            id: savedColumn
            width: saved.width - Theme.md
            spacing: Theme.sm

            SectionTitle {
                visible: root.extensions.watching.length > 0
                text: qsTr("Continue Watching")
            }
            ListView {
                id: watchingList
                visible: count > 0
                width: parent.width
                height: 320
                orientation: ListView.Horizontal
                spacing: Theme.md
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                T.ScrollBar.horizontal: Scroller {}
                model: root.extensions.watching
                delegate: SavedCard {
                    height: watchingList.height - Theme.md
                    removeLabel: qsTr("Remove from Continue Watching")
                    line: !modelData.episode ? qsTr("Go on watching") : modelData.watched ? qsTr("Next after %1").arg(modelData.episode) : qsTr("Go on with %1").arg(modelData.episode)
                    onRemoveRequested: root.extensions.forgetWatching(modelData.source, modelData.link)
                }
            }

            SectionTitle {
                visible: root.extensions.favorites.length > 0
                topPadding: watchingList.visible ? Theme.lg : 0
                text: qsTr("Favorites")
            }
            Flow {
                width: parent.width
                spacing: Theme.md
                Repeater {
                    model: root.extensions.favorites
                    SavedCard {
                        height: 300
                        removeLabel: qsTr("Remove from Favorites")
                        onRemoveRequested: root.extensions.removeFavorite(modelData.source, modelData.link)
                    }
                }
            }
        }
        EmptyHint {
            anchors.centerIn: parent
            visible: !root.hasSaved
            icon: "bookmarks"
            title: qsTr("Nothing kept yet")
            text: [root.extensions.continueWatchingOn ? qsTr("Series you watch through an extension appear here, so you can go on with the next episode.") : "",
                   root.extensions.favoritesOn ? qsTr("Add any title to your favorites on its page.") : ""].filter(part => part !== "").join(" ")
        }
    }

    EmptyHint {
        id: noSource
        anchors.centerIn: parent
        visible: root.extensions.sourceId === "" && root.view === "browse"
        icon: "travel_explore"
        title: root.extensions.mangayomiOn || root.extensions.stremioOn ? qsTr("Nothing to look into yet") : qsTr("The source plugins are switched off")
        text: root.extensions.mangayomiOn || root.extensions.stremioOn
              ? qsTr("Install a Mangayomi extension, or add a Stremio addon with catalogs. What they list then appears here.")
              : qsTr("Switch on Mangayomi Sources or Stremio Addons under Plugins to look into what they list.")
    }
    ActionButton {
        anchors { horizontalCenter: parent.horizontalCenter; top: noSource.bottom; topMargin: Theme.md }
        visible: noSource.visible
        large: true
        highlighted: true
        text: qsTr("Open Plugins")
        icon.name: "extension"
        onClicked: root.extensionsRequested()
    }

    component SectionTitle: Text {
        font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
        color: Theme.text
    }

    // A title of My Titles, with the plugin it comes from.
    component SavedCard: T.AbstractButton {
        id: savedCard
        required property var modelData
        property string line
        required property string removeLabel
        signal removeRequested()
        width: 170
        focusPolicy: Qt.TabFocus
        Accessible.name: [modelData.title, line, modelData.sourceName].filter(part => part !== "").join(", ")
        onClicked: root.extensions.openSaved(modelData.source, modelData.link)
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        CoverArt {
            id: savedPoster
            width: parent.width
            height: parent.height - savedText.height - Theme.xs
            placeholder: "movie"
            source: savedCard.modelData.cover
            opacity: savedCard.modelData.available ? 1 : 0.45
            border.width: Theme.borderWidth
            border.color: savedCard.hovered || savedCard.visualFocus ? Theme.accent : Theme.outlineVariant
        }
        IconButton {
            anchors { top: savedPoster.top; right: savedPoster.right; margins: Theme.xs }
            visible: savedCard.hovered || savedCard.visualFocus || hovered || visualFocus
            primary: true
            label: savedCard.removeLabel
            icon.name: "close"
            onClicked: savedCard.removeRequested()
        }
        Column {
            id: savedText
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            Text {
                width: parent.width
                text: savedCard.modelData.title
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font { family: Theme.body; pixelSize: 13; weight: Font.Medium }
                color: Theme.text
            }
            Text {
                width: parent.width
                visible: text !== ""
                text: savedCard.line
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font { family: Theme.body; pixelSize: 12 }
                color: Theme.accent
            }
            Text {
                width: parent.width
                text: savedCard.modelData.available ? savedCard.modelData.sourceName
                    : savedCard.modelData.sourceName ? qsTr("Not installed: %1").arg(savedCard.modelData.sourceName) : qsTr("Extension not installed")
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font { family: Theme.mono; pixelSize: 11 }
                color: Theme.textMuted
            }
        }
    }

    component ListEntry: T.AbstractButton {
        id: entry
        property string details
        property string iconName
        property bool current: false
        height: 48
        focusPolicy: Qt.TabFocus
        Accessible.name: text
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        background: Rectangle {
            radius: Theme.radius
            color: entry.current ? Theme.selected : Theme.surface
            border.width: Theme.borderWidth
            border.color: entry.hovered || entry.visualFocus ? Theme.accent : Theme.outlineVariant
        }
        contentItem: RowLayout {
            spacing: Theme.sm
            Icon { visible: entry.iconName !== ""; Layout.leftMargin: Theme.sm; name: entry.iconName; color: Theme.accent }
            Column {
                Layout.fillWidth: true
                Layout.leftMargin: entry.iconName === "" ? Theme.md : 0
                Layout.rightMargin: Theme.md
                Text {
                    width: parent.width
                    text: entry.text
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font { family: Theme.body; pixelSize: 14 }
                    color: entry.current ? Theme.textOnSelected : Theme.text
                }
                Text {
                    width: parent.width
                    visible: text !== ""
                    text: entry.details
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font { family: Theme.mono; pixelSize: 11 }
                    color: Theme.textMuted
                }
            }
        }
    }
}
