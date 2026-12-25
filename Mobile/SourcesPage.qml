import QtQuick

// Where titles and streams come from: Stremio addons and Mangayomi extensions.
Item {
    id: root
    required property var extensions
    required property var stremio
    property string view: "" ///< "stremio" or "mangayomi".

    function goBack(): bool {
        if (view === "mangayomi" && mangayomi.goBack())
            return true;
        const wasOpen = view !== "";
        view = "";
        return wasOpen;
    }

    Column {
        visible: root.view === ""
        width: parent.width
        spacing: Style.gap
        PageTitle { width: parent.width; text: qsTr("Sources") }
        ListRow {
            width: parent.width
            title: qsTr("Stremio addons")
            details: root.stremio.count === 1 ? qsTr("1 addon") : qsTr("%1 addons").arg(root.stremio.count)
            onClicked: root.view = "stremio"
        }
        ListRow {
            width: parent.width
            title: qsTr("Mangayomi extensions")
            details: qsTr("%1 installed").arg(root.extensions.installedCount)
            onClicked: root.view = "mangayomi"
        }
        AppText {
            width: parent.width
            muted: true
            text: qsTr("Addons and extensions are made by other people. Only add those you trust and may use.")
        }
    }
    AddonsPage { visible: root.view === "stremio"; anchors.fill: parent; stremio: root.stremio; onBackRequested: root.goBack() }
    ExtensionsPage { id: mangayomi; visible: root.view === "mangayomi"; anchors.fill: parent; extensions: root.extensions; onBackRequested: root.goBack() }
}
