pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// The page of the Stremio plugin: which addons are installed, and adding more
// by their address. What they list shows in Browse Online.
Item {
    id: root

    required property ExtensionController extensions
    required property StremioController stremio
    required property ConfirmDialog confirmDialog
    signal catalogRequested(string id)
    signal backRequested()

    /// Official addons of Stremio, offered while they are not installed.
    readonly property var suggestions: [
        { host: "v3-cinemeta.strem.io", name: qsTr("Cinemeta"), about: qsTr("catalogs and details of films and series"),
          address: "https://v3-cinemeta.strem.io/manifest.json" },
        { host: "opensubtitles-v3.strem.io", name: qsTr("OpenSubtitles"), about: qsTr("subtitles"),
          address: "https://opensubtitles-v3.strem.io/manifest.json" }
    ].filter(suggestion => !stremio.addons.some(addon => addon.address === suggestion.host))

    function add(text: string): void {
        addField.invalid = !stremio.add(text);
        if (!addField.invalid)
            addField.text = "";
    }
    function canBrowse(addon: var): bool {
        return extensions.stremioOn && addon.catalogs > 0 && (!addon.adult || extensions.showAdult);
    }

    PageHeader {
        id: header
        width: parent.width
        canGoBack: true
        onBackRequested: root.backRequested()
        title: qsTr("Stremio")
        details: root.stremio.busy ? qsTr("Loading...") : qsTr("%1 installed").arg(root.stremio.count)
        ActionButton {
            large: true
            visible: root.stremio.count > 0
            enabled: !root.stremio.busy
            text: qsTr("Refresh")
            icon.name: "refresh"
            onClicked: root.stremio.refresh()
        }
    }

    Flickable {
        id: page
        objectName: "stremioPage"
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom; leftMargin: Theme.lg; rightMargin: Theme.md; topMargin: Theme.lg }
        contentHeight: column.height + Theme.lg
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}

        Column {
            id: column
            width: page.width - Theme.md
            spacing: Theme.sm

            Text {
                width: parent.width
                bottomPadding: Theme.sm
                text: root.extensions.stremioOn
                    ? qsTr("Watch films and series through Stremio addons. Catalog addons list titles, stream addons find what to play for them, and subtitle addons add subtitles. Addons are made by other people; only add those you trust and may use. Torrents cannot be played here.")
                    : qsTr("The Stremio plugin is switched off, so Browse Online shows none of its addons. Switch it on under Plugins. The addons stay.")
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font { family: Theme.body; pixelSize: 14 }
                color: Theme.textMuted
            }

            // --- Adding ---
            SectionTitle { text: qsTr("Add an Addon") }
            RowLayout {
                width: parent.width
                spacing: Theme.sm
                SearchField {
                    id: addField
                    objectName: "addonAddress"
                    property bool invalid: false
                    Layout.fillWidth: true
                    implicitHeight: 36
                    iconName: "add_link"
                    font { family: Theme.mono; pixelSize: 13 }
                    inputMethodHints: Qt.ImhUrlCharactersOnly
                    placeholderText: qsTr("https://.../manifest.json, or a stremio:// link")
                    Accessible.name: qsTr("Address of an addon")
                    onTextChanged: invalid = false
                    onAccepted: if (text.trim() !== "") root.add(text)
                }
                ActionButton {
                    large: true
                    primary: true
                    enabled: addField.text.trim() !== "" && !root.stremio.busy
                    text: qsTr("Add")
                    icon.name: "add"
                    onClicked: root.add(addField.text)
                }
            }
            Hint {
                visible: addField.invalid || root.stremio.error !== ""
                text: addField.invalid ? qsTr("This is no address.") : root.stremio.error
                color: Theme.danger
            }
            Hint {
                text: qsTr("Addons that need setting up, such as for an account, have a Configure page on their website. Set them up there, then add the address it gives you.")
            }
            Flow {
                objectName: "addonSuggestions"
                width: parent.width
                visible: root.suggestions.length > 0
                spacing: Theme.xs
                Repeater {
                    model: root.suggestions
                    ActionButton {
                        required property var modelData
                        enabled: !root.stremio.busy
                        text: qsTr("Add %1 (%2)").arg(modelData.name).arg(modelData.about)
                        icon.name: "add"
                        onClicked: root.stremio.add(modelData.address)
                    }
                }
            }

            // --- Installed ---
            SectionTitle { text: qsTr("Installed (%1)").arg(root.stremio.count) }
            Repeater {
                id: addonList
                objectName: "addonList"
                model: root.stremio.addons
                delegate: Card {
                    id: addon
                    required property var modelData
                    required property int index
                    height: Math.max(72, addonRow.implicitHeight + 2 * Theme.md)
                    RowLayout {
                        id: addonRow
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: Theme.md; rightMargin: Theme.md }
                        spacing: Theme.md
                        CoverArt {
                            Layout.alignment: Qt.AlignTop
                            implicitWidth: 40; implicitHeight: 40
                            placeholder: "widgets"
                            source: addon.modelData.logo
                        }
                        Column {
                            Layout.fillWidth: true
                            spacing: 2
                            Row {
                                width: parent.width
                                spacing: Theme.sm
                                Text {
                                    width: Math.min(implicitWidth, parent.width - (adultTag.visible ? adultTag.width + Theme.sm : 0))
                                    text: addon.modelData.name
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    font { family: Theme.headline; pixelSize: 15; variableAxes: ({ "wght": 600 }) }
                                    color: Theme.text
                                }
                                Text {
                                    id: adultTag
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: addon.modelData.adult
                                    text: "18+"
                                    font { family: Theme.mono; pixelSize: 11 }
                                    color: Theme.danger
                                }
                            }
                            Text {
                                width: parent.width
                                visible: text !== ""
                                text: addon.modelData.description
                                textFormat: Text.PlainText
                                wrapMode: Text.Wrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                                font { family: Theme.body; pixelSize: 12 }
                                color: Theme.textMuted
                            }
                            Text {
                                width: parent.width
                                text: [addon.modelData.provides.join(", "), addon.modelData.types.join(", "),
                                       addon.modelData.version !== "" ? "v" + addon.modelData.version : "", addon.modelData.address]
                                    .filter(part => part !== "").join(" · ")
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                font { family: Theme.mono; pixelSize: 11 }
                                color: Theme.accent
                            }
                        }
                        ActionButton {
                            visible: addon.modelData.catalogs > 0
                            highlighted: true
                            enabled: root.canBrowse(addon.modelData)
                            text: qsTr("Browse")
                            icon.name: "travel_explore"
                            onClicked: root.catalogRequested(addon.modelData.id)
                        }
                        ActionButton {
                            visible: addon.modelData.configureUrl !== ""
                            text: qsTr("Configure")
                            icon.name: "open_in_new"
                            onClicked: Qt.openUrlExternally(addon.modelData.configureUrl)
                        }
                        ActionButton {
                            danger: true
                            text: qsTr("Remove")
                            icon.name: "delete"
                            Accessible.name: qsTr("Remove %1").arg(addon.modelData.name)
                            onClicked: root.confirmDialog.ask(qsTr("Remove this addon?"), qsTr("%1 is no longer asked for titles, streams or subtitles.").arg(addon.modelData.name),
                                                              qsTr("Remove"), () => root.stremio.remove(addon.modelData.id))
                        }
                    }
                }
            }
            Hint {
                visible: addonList.count === 0
                text: qsTr("No addon yet. Start with one that has catalogs, such as Cinemeta, then add addons for streams and subtitles.")
            }
            Hint {
                visible: addonList.count > 0
                topPadding: Theme.sm
                text: qsTr("Streams are asked of every addon that has them, and listed in this order. Configure opens the addon's own page in your browser.")
            }
        }
    }

    component SectionTitle: Text {
        topPadding: Theme.md
        bottomPadding: Theme.xs
        font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
        color: Theme.text
    }
    component Card: Rectangle {
        width: parent ? parent.width : 0
        radius: Theme.radiusLarge
        color: Theme.surface
        border.width: Theme.borderWidth
        border.color: Theme.outlineVariant
    }
    component Hint: Text {
        width: parent ? parent.width : 0
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        font { family: Theme.body; pixelSize: 13 }
        color: Theme.textMuted
    }
}
