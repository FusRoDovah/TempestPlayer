pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// The plugins that come with TempestPlayer. Each can be switched off, and
// opened: Mangayomi Sources and Stremio Addons have pages of their own, the
// others show in Browse Online.
Item {
    id: root

    required property ExtensionController extensions
    required property StremioController stremio
    /// Opens what a plugin shows, such as "saved" for My Titles in Browse Online.
    signal openRequested(string where)
    signal mangayomiRequested()
    signal stremioRequested()

    /// "" for all, otherwise a category of the plugins.
    property string category: ""

    readonly property var plugins: [
        {
            key: "mangayomi",
            name: qsTr("Mangayomi Sources"),
            icon: "hub",
            category: "sources",
            description: qsTr("Films and series from websites through Mangayomi extensions: add repositories, install their extensions and look into them in Browse Online."),
            on: extensions.mangayomiOn,
            status: extensions.installedCount === 1 ? qsTr("1 extension installed") : qsTr("%1 extensions installed").arg(extensions.installedCount),
            action: qsTr("Open"),
            actionIcon: "hub"
        },
        {
            key: "stremio",
            name: qsTr("Stremio Addons"),
            icon: "widgets",
            category: "sources",
            description: qsTr("Films and series from Stremio addons: add an addon by its address, then look into its catalogs in Browse Online. The streams of all addons are offered together."),
            on: extensions.stremioOn,
            status: stremio.count === 1 ? qsTr("1 addon installed") : qsTr("%1 addons installed").arg(stremio.count),
            action: qsTr("Open"),
            actionIcon: "widgets"
        },
        {
            key: "continueWatching",
            name: qsTr("Continue Watching"),
            icon: "play_circle",
            category: "library",
            description: qsTr("Keeps the series you stream through extensions and addons, so you can go on with the next episode. Shown in Browse Online under My Titles."),
            on: extensions.continueWatchingOn,
            status: root.titles(extensions.watching.length),
            action: qsTr("My Titles"),
            actionIcon: "bookmarks"
        },
        {
            key: "favorites",
            name: qsTr("Favorites"),
            icon: "favorite",
            category: "library",
            description: qsTr("Keep any title of any extension or addon in one list, with Add to Favorites on its page. Shown in Browse Online under My Titles."),
            on: extensions.favoritesOn,
            status: root.titles(extensions.favorites.length),
            action: qsTr("My Titles"),
            actionIcon: "bookmarks"
        }
    ]
    readonly property var categories: [
        { value: "", text: qsTr("All (%1)").arg(plugins.length) },
        { value: "sources", text: qsTr("Sources (%1)").arg(plugins.filter(plugin => plugin.category === "sources").length) },
        { value: "library", text: qsTr("Library (%1)").arg(plugins.filter(plugin => plugin.category === "library").length) }
    ]
    readonly property var shown: plugins.filter(plugin => (category === "" || plugin.category === category)
        && (filter.text.trim() === "" || (plugin.name + "\n" + plugin.description).toLowerCase().includes(filter.text.trim().toLowerCase())))

    function titles(count: int): string {
        return count === 1 ? qsTr("1 title kept") : qsTr("%1 titles kept").arg(count);
    }
    function categoryName(category: string): string {
        return category === "sources" ? qsTr("SOURCE") : qsTr("LIBRARY");
    }
    function setOn(key: string, on: bool): void {
        if (key === "continueWatching")
            extensions.continueWatchingOn = on;
        else if (key === "favorites")
            extensions.favoritesOn = on;
        else if (key === "mangayomi")
            extensions.mangayomiOn = on;
        else if (key === "stremio")
            extensions.stremioOn = on;
    }
    function open(key: string): void {
        if (key === "mangayomi")
            mangayomiRequested();
        else if (key === "stremio")
            stremioRequested();
        else
            openRequested("saved");
    }

    PageHeader {
        id: header
        width: parent.width
        icon: "extension"
        title: qsTr("Plugins")
        details: qsTr("%1 installed · %2 on").arg(root.plugins.length).arg(root.plugins.filter(plugin => plugin.on).length)
    }

    // Not part of the list, which takes the keyboard each time its cards change.
    RowLayout {
        id: tools
        anchors { left: parent.left; right: parent.right; top: header.bottom; leftMargin: Theme.lg; rightMargin: Theme.lg; topMargin: Theme.lg }
        spacing: Theme.md
        TabStrip {
            objectName: "pluginCategories"
            options: root.categories
            current: root.category
            onSelected: value => root.category = value
        }
        Item { Layout.fillWidth: true }
        SearchField {
            id: filter
            objectName: "pluginSearch"
            Layout.preferredWidth: 240
            placeholderText: qsTr("Filter plugins...")
        }
    }

    Flickable {
        anchors { left: parent.left; right: parent.right; top: tools.bottom; bottom: parent.bottom; leftMargin: Theme.lg; rightMargin: Theme.md; topMargin: Theme.md }
        contentHeight: column.height + Theme.lg
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}

        Column {
            id: column
            width: parent.width - Theme.md
            spacing: Theme.sm

            Repeater {
                model: root.shown
                delegate: Rectangle {
                    id: card
                    required property var modelData
                    objectName: "plugin_" + modelData.key
                    width: column.width
                    height: Math.max(84, content.implicitHeight + 2 * Theme.md)
                    radius: Theme.radiusLarge
                    color: Theme.surface
                    border.width: Theme.borderWidth
                    border.color: cardHover.hovered && modelData.on ? Theme.accent : modelData.on ? Theme.outline : Theme.outlineVariant
                    // The whole card opens the plugin.
                    HoverHandler { id: cardHover; enabled: card.modelData.on; cursorShape: Qt.PointingHandCursor }
                    TapHandler { enabled: card.modelData.on; onTapped: root.open(card.modelData.key) }

                    RowLayout {
                        id: content
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: Theme.md; rightMargin: Theme.md }
                        spacing: Theme.md
                        Rectangle {
                            Layout.alignment: Qt.AlignTop
                            implicitWidth: 44; implicitHeight: 44
                            radius: Theme.radius
                            color: Theme.surfaceHigh
                            Icon {
                                anchors.centerIn: parent
                                name: card.modelData.icon
                                size: 24
                                color: card.modelData.on ? Theme.accent : Theme.textMuted
                            }
                        }
                        Column {
                            Layout.fillWidth: true
                            spacing: Theme.xs
                            Flow {
                                width: parent.width
                                spacing: Theme.xs
                                Text {
                                    text: card.modelData.name
                                    textFormat: Text.PlainText
                                    font { family: Theme.headline; pixelSize: 15; variableAxes: ({ "wght": 600 }) }
                                    color: Theme.text
                                    rightPadding: Theme.xs
                                }
                                Tag { text: qsTr("BUILT-IN"); textColor: Theme.accent }
                                Tag { text: root.categoryName(card.modelData.category); textColor: Theme.textMuted }
                                Tag { visible: !card.modelData.on; text: qsTr("OFF"); textColor: Theme.textMuted }
                            }
                            Text {
                                width: parent.width
                                text: card.modelData.description
                                textFormat: Text.PlainText
                                wrapMode: Text.Wrap
                                font { family: Theme.body; pixelSize: 13 }
                                color: Theme.textMuted
                            }
                            Text {
                                width: parent.width
                                visible: card.modelData.on
                                text: card.modelData.status
                                textFormat: Text.PlainText
                                font { family: Theme.mono; pixelSize: 11 }
                                color: Theme.accent
                            }
                        }
                        ActionButton {
                            visible: card.modelData.on
                            text: card.modelData.action
                            icon.name: card.modelData.actionIcon
                            onClicked: root.open(card.modelData.key)
                        }
                        Toggle {
                            objectName: "pluginSwitch_" + card.modelData.key
                            implicitWidth: 44
                            Accessible.name: card.modelData.name
                            checked: card.modelData.on
                            onToggled: root.setOn(card.modelData.key, checked)
                        }
                    }
                }
            }

            Text {
                width: parent.width
                visible: root.shown.length === 0
                topPadding: Theme.lg
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("No plugin matches.")
                font { family: Theme.body; pixelSize: 14 }
                color: Theme.textMuted
            }
            Text {
                width: parent.width
                topPadding: Theme.md
                text: qsTr("Switched off, a plugin keeps what it saved until you switch it on again.")
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font { family: Theme.body; pixelSize: 13 }
                color: Theme.textMuted
            }
        }
    }

    // A small label such as BUILT-IN.
    component Tag: Rectangle {
        property alias text: label.text
        property alias textColor: label.color
        implicitWidth: label.implicitWidth + 2 * Theme.xs + 2
        implicitHeight: label.implicitHeight + 4
        radius: Theme.radius
        color: Theme.surfaceHigh
        Text {
            id: label
            anchors.centerIn: parent
            font { family: Theme.mono; pixelSize: 11 }
        }
    }
}
