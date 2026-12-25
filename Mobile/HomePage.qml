pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// What to go on with, and the favorites.
Flickable {
    id: root
    required property var extensions
    signal browseRequested()
    readonly property int columns: Math.max(3, Math.floor(width / 150))
    readonly property real cell: (width - (columns - 1) * Style.gap) / columns
    contentHeight: column.height + Style.gap
    clip: true

    component Titles: Column {
        id: titles
        property string heading
        property var entries: []
        signal held(var entry)
        width: root.width
        visible: entries.length > 0
        spacing: Style.gap
        AppText { text: titles.heading; font { family: Style.headline; pixelSize: 19 } }
        Grid {
            columns: root.columns
            spacing: Style.gap
            Repeater {
                model: titles.entries
                Cover {
                    required property var modelData
                    width: root.cell
                    title: modelData.title
                    details: (modelData.episode ?? "") !== "" ? modelData.episode : modelData.sourceName
                    cover: modelData.cover
                    enabled: modelData.available
                    onClicked: root.extensions.openSaved(modelData.source, modelData.link)
                    onPressAndHold: titles.held(modelData)
                }
            }
        }
    }

    Column {
        id: column
        width: parent.width
        spacing: 20
        PageTitle { width: parent.width; text: "TempestPlayer" }
        Titles { heading: qsTr("Continue Watching"); entries: root.extensions.watching; onHeld: entry => menu.ask(entry, true) }
        Titles { heading: qsTr("Favorites"); entries: root.extensions.favorites; onHeld: entry => menu.ask(entry, false) }
        AppText {
            visible: root.extensions.watching.length === 0 && root.extensions.favorites.length === 0
            width: parent.width
            muted: true
            text: qsTr("What you watch and your favorites appear here.")
        }
        BigButton { visible: root.extensions.watching.length === 0; text: qsTr("Browse"); symbol: "travel_explore"; primary: true; onClicked: root.browseRequested() }
    }

    Sheet {
        id: menu
        property var entry: null
        property bool isWatching: false
        function ask(entry: var, isWatching: bool): void { menu.entry = entry; menu.isWatching = isWatching; open(); }
        title: entry?.title ?? ""
        BigButton {
            width: parent.width
            text: menu.isWatching ? qsTr("Remove from Continue Watching") : qsTr("Remove from Favorites")
            symbol: "delete"
            onClicked: {
                menu.close();
                if (menu.isWatching)
                    root.extensions.forgetWatching(menu.entry.source, menu.entry.link);
                else
                    root.extensions.removeFavorite(menu.entry.source, menu.entry.link);
            }
        }
    }
}
