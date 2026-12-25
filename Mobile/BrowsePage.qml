pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Looks through what an addon or extension lists.
Item {
    id: root
    required property var extensions
    signal sourcesRequested()
    // As in ExtensionController.Listing.
    readonly property int popular: 0
    readonly property int latest: 1
    readonly property int search: 2
    readonly property bool isEmpty: extensions.sources.length === 0

    onVisibleChanged: if (visible) openFirst()
    function openFirst(): void {
        if (extensions.sourceId === "" && !isEmpty)
            extensions.openSource(extensions.sources[0].value);
    }
    function find(title: string): void {
        field.text = title;
        extensions.show(search, title);
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Style.gap
        PageTitle { Layout.fillWidth: true; text: qsTr("Browse") }
        RowLayout {
            visible: !root.isEmpty
            Layout.fillWidth: true
            spacing: 8
            BigButton {
                Layout.fillWidth: true
                text: root.extensions.sourceName || qsTr("Choose a source")
                symbol: "expand_more"
                onClicked: sourceSheet.open()
            }
            BigButton {
                visible: root.extensions.sourceId !== "" && !root.extensions.sourceId.startsWith("stremio:")
                symbol: "tune"
                Accessible.name: qsTr("Settings of this source")
                onClicked: options.ask(root.extensions.sourceId, root.extensions.sourceName)
            }
            BigButton {
                visible: root.extensions.hasLatest
                text: root.extensions.listing === root.latest ? qsTr("Latest") : qsTr("Popular")
                symbol: "swap_vert"
                onClicked: { field.clear(); root.extensions.show(root.extensions.listing === root.latest ? root.popular : root.latest); }
            }
        }
        Field {
            id: field
            visible: !root.isEmpty
            Layout.fillWidth: true
            placeholderText: qsTr("Search %1").arg(root.extensions.sourceName)
            EnterKey.type: Qt.EnterKeySearch
            onAccepted: {
                Qt.inputMethod.commit();
                root.extensions.show(text.trim() === "" ? root.popular : root.search, text.trim());
                focus = false;
            }
            Connections {
                target: root.extensions
                function onSourceChanged() { if (root.extensions.query === "") field.clear(); }
            }
        }
        GridView {
            id: grid
            readonly property int columns: Math.max(3, Math.floor(width / 150))
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.rightMargin: -Style.gap // The gap after the last column.
            clip: true
            cellWidth: width / columns
            cellHeight: (cellWidth - Style.gap) * 1.5 + 46 + Style.gap
            model: root.extensions.results
            delegate: Cover {
                required property int index
                required property var model
                width: grid.cellWidth - Style.gap
                title: model.title
                cover: model.cover
                onClicked: root.extensions.openItem(index)
            }
            onAtYEndChanged: if (atYEnd && count > 0) root.extensions.loadMore()
            onCountChanged: if (count > 0 && contentHeight < height) Qt.callLater(root.extensions.loadMore)
        }
    }
    Column {
        anchors.centerIn: parent
        width: parent.width - 24
        spacing: Style.gap
        visible: !root.extensions.loading && grid.count === 0
        AppText {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            muted: true
            text: root.isEmpty ? qsTr("Add a Stremio addon or a Mangayomi extension first.")
                               : root.extensions.resultsError || (root.extensions.sourceId === "" ? "" : qsTr("Nothing found."))
        }
        BigButton {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: text !== ""
            text: root.isEmpty ? qsTr("Add Sources") : root.extensions.resultsError !== "" ? qsTr("Try Again") : ""
            primary: true
            onClicked: root.isEmpty ? root.sourcesRequested() : root.extensions.show(root.extensions.listing, root.extensions.query)
        }
    }
    BusyIndicator { anchors.centerIn: parent; palette.dark: Style.accent; running: root.extensions.loading && grid.count === 0; visible: running }

    Sheet {
        id: sourceSheet
        title: qsTr("Source")
        ChoiceList {
            options: root.extensions.sources
            current: root.extensions.sourceId
            onSelected: value => { sourceSheet.close(); field.clear(); root.extensions.openSource(value); }
        }
    }
    OptionsSheet { id: options; extensions: root.extensions }
}
