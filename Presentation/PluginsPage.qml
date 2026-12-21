pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// The plugins that come with TempestPlayer. Each can be switched off.
// Video sources from Mangayomi have their own page.
Item {
    id: root

    required property ExtensionController extensions
    /// Opens what a plugin shows, such as "saved" for the catalog's My Titles.
    signal openRequested(string where)
    signal mangayomiRequested()

    readonly property var plugins: [
        {
            key: "continueWatching",
            name: qsTr("Continue Watching"),
            icon: "play_circle",
            description: qsTr("Keeps the series you stream through Mangayomi extensions, so you can go on with the next episode. Shown in the catalog under My Titles."),
            on: extensions.continueWatchingOn,
            count: extensions.continueWatchingOn ? root.titles(extensions.watching.length) : ""
        },
        {
            key: "favorites",
            name: qsTr("Favorites"),
            icon: "favorite",
            description: qsTr("Keep any title of any extension in one list, with Add to Favorites on its page. Shown in the catalog under My Titles."),
            on: extensions.favoritesOn,
            count: extensions.favoritesOn ? root.titles(extensions.favorites.length) : ""
        }
    ]

    function titles(count: int): string {
        return count === 1 ? qsTr("1 title") : qsTr("%1 titles").arg(count);
    }
    function setOn(key: string, on: bool): void {
        if (key === "continueWatching")
            extensions.continueWatchingOn = on;
        else if (key === "favorites")
            extensions.favoritesOn = on;
    }

    PageHeader {
        id: header
        width: parent.width
        icon: "extension"
        title: qsTr("Plugins")
        details: qsTr("%1 of %2 on").arg(root.plugins.filter(plugin => plugin.on).length).arg(root.plugins.length)
    }

    Flickable {
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom; leftMargin: Theme.lg; rightMargin: Theme.md; topMargin: Theme.lg }
        contentHeight: column.height + Theme.lg
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}

        Column {
            id: column
            width: parent.width - Theme.md
            spacing: Theme.sm

            Repeater {
                model: root.plugins
                delegate: Rectangle {
                    id: card
                    required property var modelData
                    objectName: "plugin_" + modelData.key
                    width: column.width
                    height: 84
                    radius: Theme.radiusLarge
                    color: Theme.surface
                    border.color: modelData.on ? Theme.outline : Theme.outlineVariant

                    RowLayout {
                        anchors { fill: parent; leftMargin: Theme.md; rightMargin: Theme.md }
                        spacing: Theme.md
                        Rectangle {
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
                            spacing: 2
                            Text {
                                width: parent.width
                                text: [card.modelData.name, card.modelData.count].filter(part => part !== "").join("  ·  ")
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                font { family: Theme.headline; pixelSize: 15; variableAxes: ({ "wght": 600 }) }
                                color: Theme.text
                            }
                            Text {
                                width: parent.width
                                text: card.modelData.description
                                textFormat: Text.PlainText
                                wrapMode: Text.Wrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                                font { family: Theme.body; pixelSize: 13 }
                                color: Theme.textMuted
                            }
                        }
                        ActionButton {
                            visible: card.modelData.on
                            highlighted: true
                            text: qsTr("Open")
                            icon.name: "travel_explore"
                            onClicked: root.openRequested("saved")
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
                topPadding: Theme.md
                text: qsTr("Switched off, a plugin keeps what it saved until you switch it on again.")
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font { family: Theme.body; pixelSize: 13 }
                color: Theme.textMuted
            }

            // Video sources are not plugins of the app.
            Rectangle {
                width: parent.width
                height: 68
                radius: Theme.radiusLarge
                color: "transparent"
                border.color: Theme.outlineVariant
                RowLayout {
                    anchors { fill: parent; leftMargin: Theme.md; rightMargin: Theme.md }
                    spacing: Theme.md
                    Icon { name: "hub"; size: 24 }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Video sources come from Mangayomi extensions, which have their own page.")
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.textMuted
                    }
                    ActionButton {
                        text: qsTr("Open Mangayomi")
                        icon.name: "hub"
                        onClicked: root.mangayomiRequested()
                    }
                }
            }
        }
    }
}
