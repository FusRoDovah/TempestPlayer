pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// The Stremio addons.
Flickable {
    id: root
    required property var stremio
    signal backRequested()
    readonly property var suggestions: [
        { host: "v3-cinemeta.strem.io", name: "Cinemeta", about: qsTr("Films and series to browse"), address: "https://v3-cinemeta.strem.io/manifest.json" },
        { host: "opensubtitles-v3.strem.io", name: "OpenSubtitles", about: qsTr("Subtitles"), address: "https://opensubtitles-v3.strem.io/manifest.json" }
    ].filter(entry => !root.stremio.addons.some(addon => addon.address.includes(entry.host)))
    contentHeight: column.height + Style.gap
    clip: true
    function add(address: string): void { if (stremio.add(address)) field.clear(); }

    Column {
        id: column
        width: parent.width
        spacing: Style.gap
        PageTitle { width: parent.width; text: qsTr("Stremio addons"); canGoBack: true; onBackRequested: root.backRequested() }
        Field {
            id: field
            width: parent.width
            placeholderText: qsTr("Addon address")
            inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText
            onAccepted: if (text.trim() !== "") { Qt.inputMethod.commit(); root.add(text); focus = false; }
        }
        BigButton { width: parent.width; text: root.stremio.busy ? qsTr("Adding...") : qsTr("Add"); symbol: "add"; primary: true; enabled: field.text.trim() !== "" && !root.stremio.busy; onClicked: { field.focus = false; root.add(field.text); } }
        AppText { width: parent.width; visible: text !== ""; text: root.stremio.error; color: Style.danger }
        Repeater {
            model: root.stremio.addons
            ListRow {
                id: addon
                required property var modelData
                width: column.width
                title: modelData.name
                details: modelData.provides.join(", ")
                onClicked: menu.ask(modelData)
                BigButton { symbol: "delete"; Accessible.name: qsTr("Remove %1").arg(addon.modelData.name); onClicked: menu.ask(addon.modelData) }
            }
        }
        AppText { visible: root.suggestions.length > 0; text: qsTr("To start with"); font { family: Style.headline; pixelSize: 19 } }
        Repeater {
            model: root.suggestions
            ListRow {
                id: suggestion
                required property var modelData
                width: column.width
                title: modelData.name
                details: modelData.about
                onClicked: root.stremio.add(modelData.address)
                BigButton { symbol: "add"; Accessible.name: qsTr("Add %1").arg(suggestion.modelData.name); onClicked: root.stremio.add(suggestion.modelData.address) }
            }
        }
    }
    Sheet {
        id: menu
        property var addon: null
        function ask(addon: var): void { menu.addon = addon; open(); }
        title: addon?.name ?? ""
        contentSpacing: Style.gap
        AppText { width: parent.width; muted: true; text: menu.addon?.description ?? "" }
        BigButton { width: parent.width; text: qsTr("Remove"); symbol: "delete"; onClicked: { menu.close(); root.stremio.remove(menu.addon.id); } }
    }
}
