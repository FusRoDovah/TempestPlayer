pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Templates as T

// Installs, updates and removes extensions, and manages where they come from.
Item {
    id: root

    required property ExtensionController extensions
    required property ConfirmDialog confirmDialog
    signal catalogRequested(string id)

    enum Tab { Plugins, Repositories }
    property int tab: ExtensionsPage.Plugins
    readonly property bool hasAny: extensions.repositories.length > 0 || extensions.installedCount > 0

    onVisibleChanged: if (visible) extensions.ensureCatalog()

    ExtensionEditor {
        id: editor
        objectName: "extensionEditor"
        anchors.fill: parent
        visible: isOpen
        extensions: root.extensions
        confirmDialog: root.confirmDialog
        onCatalogRequested: id => root.catalogRequested(id)
    }
    PageHeader {
        id: header
        visible: !editor.isOpen
        width: parent.width
        icon: "hub"
        title: qsTr("Mangayomi")
        details: root.extensions.refreshing ? qsTr("Loading...") : qsTr("%1 installed").arg(root.extensions.installedCount)
        TabStrip {
            objectName: "pluginTabs"
            anchors.verticalCenter: parent.verticalCenter
            options: [
                { value: ExtensionsPage.Plugins, text: qsTr("Extensions") },
                { value: ExtensionsPage.Repositories, text: qsTr("Repositories (%1)").arg(root.extensions.repositories.length) }
            ]
            current: root.tab
            onSelected: value => root.tab = value
        }
        ActionButton {
            large: true
            visible: root.extensions.repositories.length > 0
            enabled: !root.extensions.refreshing
            text: qsTr("Refresh")
            icon.name: "refresh"
            onClicked: root.extensions.refresh()
        }
        ActionButton {
            large: true
            text: qsTr("Write Your Own")
            icon.name: "edit"
            onClicked: editor.edit("")
        }
        ActionButton {
            large: true
            highlighted: true
            text: qsTr("Add Repository")
            icon.name: "add_link"
            onClicked: addDialog.ask()
        }
    }

    // Not part of the list, which takes the keyboard each time its rows change.
    RowLayout {
        id: tools
        anchors { left: parent.left; right: parent.right; top: header.bottom; leftMargin: Theme.lg; rightMargin: Theme.lg; topMargin: Theme.lg }
        visible: !editor.isOpen && root.tab === ExtensionsPage.Plugins && root.hasAny
        spacing: Theme.md
        SearchField {
            id: filter
            objectName: "pluginFilter"
            Layout.preferredWidth: 320
            placeholderText: qsTr("Filter extensions...")
            onTextChanged: root.extensions.searchText = text
        }
        SelectBox {
            id: repositoryBox
            objectName: "repositoryFilter"
            Accessible.name: qsTr("Repository")
            implicitWidth: 280
            textRole: "text"
            valueRole: "value"
            model: [{ value: "", text: qsTr("All repositories") }, { value: "own", text: qsTr("Written by you") }]
                .concat(root.extensions.repositories.map(repository => ({ value: repository.address, text: repository.title })))
            onActivated: root.extensions.repositoryFilter = currentValue
            Binding on currentIndex { value: repositoryBox.indexOfValue(root.extensions.repositoryFilter) }
        }
        Item { Layout.fillWidth: true }
    }

    ListView {
        id: list
        visible: !editor.isOpen && root.tab === ExtensionsPage.Plugins
        anchors { left: parent.left; right: parent.right; top: tools.bottom; topMargin: Theme.md; bottom: parent.bottom; leftMargin: Theme.lg; rightMargin: Theme.md }
        clip: true
        spacing: Theme.sm
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}
        model: root.extensions.extensions
        // Keeps the place while downloads change the list.
        property real kept: 0
        function restore(): void { contentY = originY + Math.min(kept, Math.max(0, contentHeight - height)); }
        onModelChanged: Qt.callLater(restore)
        onOriginYChanged: if (kept === 0) Qt.callLater(restore)
        onMovementEnded: kept = contentY - originY
        onContentYChanged: if (T.ScrollBar.vertical.pressed || moving) kept = contentY - originY

        footer: Item { width: 1; height: Theme.lg }

        delegate: Rectangle {
            id: row
            required property var modelData
            width: list.width - Theme.md
            height: 68
            radius: Theme.radiusLarge
            color: Theme.surface
            border.color: modelData.installed ? Theme.outline : Theme.outlineVariant

            RowLayout {
                anchors { fill: parent; leftMargin: Theme.md; rightMargin: Theme.md }
                spacing: Theme.md
                CoverArt {
                    implicitWidth: 40; implicitHeight: 40
                    placeholder: "extension"
                    source: row.modelData.icon
                }
                Column {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        width: parent.width
                        text: row.modelData.name
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        font { family: Theme.headline; pixelSize: 15; variableAxes: ({ "wght": 600 }) }
                        color: Theme.text
                    }
                    Text {
                        width: parent.width
                        text: [row.modelData.language, "v" + row.modelData.version, row.modelData.website, row.modelData.adult ? qsTr("Adults only") : ""]
                            .filter(part => part !== "" && part !== "v").join(" · ")
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        font { family: Theme.mono; pixelSize: 11 }
                        color: Theme.textMuted
                    }
                }
                ActionButton {
                    visible: !row.modelData.installed || row.modelData.update !== ""
                    enabled: !row.modelData.busy
                    text: row.modelData.busy ? qsTr("Installing...") : row.modelData.installed ? qsTr("Update to %1").arg(row.modelData.update) : qsTr("Install")
                    icon.name: row.modelData.installed ? "upgrade" : "download"
                    onClicked: root.extensions.install(row.modelData.id)
                }
                ActionButton {
                    visible: row.modelData.installed
                    highlighted: true
                    text: qsTr("Open")
                    icon.name: "travel_explore"
                    onClicked: root.catalogRequested(row.modelData.id)
                }
                SquareButton {
                    visible: row.modelData.own
                    label: qsTr("Edit %1").arg(row.modelData.name)
                    icon.name: "edit"
                    onClicked: editor.edit(row.modelData.id)
                }
                SquareButton {
                    visible: row.modelData.installed
                    danger: true
                    label: qsTr("Remove %1").arg(row.modelData.name)
                    icon.name: "delete"
                    onClicked: root.confirmDialog.ask(qsTr("Remove this extension?"), qsTr("%1 and its settings are deleted.").arg(row.modelData.name),
                                                      qsTr("Remove"), () => root.extensions.remove(row.modelData.id))
                }
            }
        }
    }

    ListView {
        id: repositoryList
        objectName: "repositoryList"
        visible: !editor.isOpen && root.tab === ExtensionsPage.Repositories
        anchors { left: parent.left; right: parent.right; top: header.bottom; topMargin: Theme.lg; bottom: parent.bottom; leftMargin: Theme.lg; rightMargin: Theme.md }
        clip: true
        spacing: Theme.sm
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}
        model: root.extensions.repositories
        footer: Item { width: 1; height: Theme.lg }
        delegate: Rectangle {
            id: repository
            required property var modelData
            width: repositoryList.width - Theme.md
            height: 68
            radius: Theme.radiusLarge
            color: Theme.surface
            border.color: modelData.error !== "" ? Theme.dangerOutline : Theme.outlineVariant
            RowLayout {
                anchors { fill: parent; leftMargin: Theme.md; rightMargin: Theme.md }
                spacing: Theme.md
                Icon { name: repository.modelData.isFile ? "description" : "link"; color: repository.modelData.error !== "" ? Theme.danger : Theme.accent }
                Column {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        width: parent.width
                        text: repository.modelData.title
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        font { family: Theme.headline; pixelSize: 15; variableAxes: ({ "wght": 600 }) }
                        color: Theme.text
                    }
                    Text {
                        width: parent.width
                        text: repository.modelData.error !== "" ? repository.modelData.error
                            : [qsTr("%1 extensions, %2 installed").arg(repository.modelData.count).arg(repository.modelData.installed),
                               repository.modelData.unsupported > 0 ? qsTr("%1 more for manga, novels or Dart").arg(repository.modelData.unsupported) : ""]
                              .filter(part => part !== "").join(" · ")
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        font { family: Theme.body; pixelSize: 12 }
                        color: repository.modelData.error !== "" ? Theme.danger : Theme.textMuted
                    }
                    Text {
                        width: parent.width
                        text: repository.modelData.name
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                        font { family: Theme.mono; pixelSize: 11 }
                        color: Theme.textMuted
                    }
                }
                ActionButton {
                    visible: repository.modelData.count > 0
                    text: qsTr("Show Extensions")
                    icon.name: "filter_list"
                    onClicked: {
                        root.extensions.repositoryFilter = repository.modelData.address;
                        root.tab = ExtensionsPage.Plugins;
                    }
                }
                SquareButton {
                    danger: true
                    label: qsTr("Remove %1").arg(repository.modelData.title)
                    icon.name: "delete"
                    onClicked: root.confirmDialog.ask(qsTr("Remove this repository?"),
                                                      qsTr("Its extensions are no longer offered. Installed ones stay."),
                                                      qsTr("Remove"), () => root.extensions.removeRepository(repository.modelData.address))
                }
            }
        }
    }

    EmptyHint {
        anchors.centerIn: parent
        visible: !editor.isOpen && root.tab === ExtensionsPage.Repositories && repositoryList.count === 0
        icon: "link"
        title: qsTr("No repositories")
        text: qsTr("Add the address of a Mangayomi anime index to find extensions. Only add those you trust.")
    }
    EmptyHint {
        anchors.centerIn: parent
        visible: !editor.isOpen && root.tab === ExtensionsPage.Plugins && list.count === 0 && !root.extensions.refreshing
        icon: "hub"
        title: root.extensions.repositories.length === 0 && root.extensions.installedCount === 0 ? qsTr("No extensions yet") : qsTr("Nothing found")
        text: root.extensions.repositories.length === 0 && root.extensions.installedCount === 0
            ? qsTr("Add a repository of Mangayomi extensions to find video sources. TempestPlayer brings none of its own. Extensions are made by other people; only add those you trust and may use.") : ""
    }

    FileDialog {
        id: fileDialog
        title: qsTr("Choose a list of extensions")
        nameFilters: [qsTr("Mangayomi extensions") + " (*.json)", qsTr("All files") + " (*)"]
        onAccepted: {
            if (root.extensions.addRepository(selectedFile.toString())) {
                addDialog.close();
                root.tab = ExtensionsPage.Repositories;
            }
        }
    }
    Panel {
        id: addDialog
        property bool invalid: false
        title: qsTr("Add a repository")
        width: 520

        function ask(): void {
            address.text = "";
            invalid = false;
            open();
            address.forceActiveFocus();
        }
        function accept(): void {
            invalid = !root.extensions.addRepository(address.text);
            if (!invalid) {
                close();
                root.tab = ExtensionsPage.Repositories;
            }
        }

        SearchField {
            id: address
            Layout.fillWidth: true
            iconName: "link"
            font { family: Theme.mono; pixelSize: 13 }
            inputMethodHints: Qt.ImhUrlCharactersOnly
            placeholderText: "https://example.com/anime_index.json"
            Accessible.name: qsTr("Address of the repository")
            onTextChanged: addDialog.invalid = false
            onAccepted: addDialog.accept()
            Keys.onEscapePressed: addDialog.close()
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: addDialog.invalid ? qsTr("This is neither an address nor a file.")
                                    : qsTr("The address of a Mangayomi anime index, an \"Add to Mangayomi\" link, or a .json file on this computer.")
            font { family: Theme.body; pixelSize: 13 }
            color: addDialog.invalid ? Theme.danger : Theme.textMuted
        }
        Row {
            Layout.alignment: Qt.AlignRight
            spacing: Theme.sm
            ActionButton { large: true; text: qsTr("Choose File..."); icon.name: "folder_open"; onClicked: fileDialog.open() }
            ActionButton { large: true; text: qsTr("Cancel"); onClicked: addDialog.close() }
            ActionButton { large: true; primary: true; enabled: address.text.trim() !== ""; text: qsTr("Add"); onClicked: addDialog.accept() }
        }
    }
}
