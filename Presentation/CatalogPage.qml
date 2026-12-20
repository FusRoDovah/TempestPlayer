pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// What an installed extension lists: first many titles, then one with its
// episodes and their streams.
Item {
    id: root

    required property ExtensionController extensions
    required property AnimeController anime
    required property AnimeSyncController animeSync
    signal extensionsRequested()
    signal accountRequested()

    readonly property var item: extensions.item ?? null

    onVisibleChanged: {
        if (visible && extensions.sourceId === "" && extensions.sources.length > 0)
            extensions.openSource(extensions.sources[0].value);
    }

    PageHeader {
        id: header
        width: parent.width
        icon: root.item ? "" : "travel_explore"
        title: root.item ? root.extensions.sourceName : qsTr("Catalog")
        canGoBack: root.item !== null
        onBackRequested: root.extensions.closeItem()
        OptionBox {
            visible: root.extensions.sources.length > 0 && root.item === null
            width: 220
            height: 36
            options: root.extensions.sources
            current: root.extensions.sourceId
            Accessible.name: qsTr("Plugin")
            onSelected: value => root.extensions.openSource(value)
        }
        SquareButton {
            visible: root.extensions.sourceId !== "" && root.item === null
            implicitWidth: 36; implicitHeight: 36
            label: qsTr("Settings of this plugin")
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
        visible: root.item === null && root.extensions.sourceId !== ""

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
            title: root.extensions.resultsError !== "" ? qsTr("The plugin reported a problem") : root.extensions.loading ? qsTr("Loading...") : qsTr("Nothing found")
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
                ActionButton {
                    text: qsTr("AniList Status...")
                    icon.name: "playlist_add_check"
                    onClicked: listDialog.ask(root.item?.title ?? "")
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
                Text {
                    text: episodeList.count === 1 ? qsTr("1 episode") : qsTr("%1 episodes").arg(episodeList.count)
                    font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                    color: Theme.text
                }
                ListView {
                    id: episodeList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: Theme.xs
                    boundsBehavior: Flickable.StopAtBounds
                    T.ScrollBar.vertical: Scroller {}
                    model: root.extensions.episodes
                    delegate: ListEntry {
                        required property int index
                        required property var modelData
                        width: episodeList.width - Theme.md
                        text: modelData.title
                        details: modelData.details
                        current: root.extensions.episode === index
                        onClicked: root.extensions.openEpisode(index)
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                spacing: Theme.sm
                Text {
                    text: qsTr("Streams")
                    font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                    color: Theme.text
                }
                Text {
                    Layout.fillWidth: true
                    visible: text !== ""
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

    EmptyHint {
        id: noSource
        anchors.centerIn: parent
        visible: root.extensions.sourceId === ""
        icon: "travel_explore"
        title: qsTr("No plugin to look into")
        text: qsTr("Install a plugin first. What it lists then appears here.")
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
