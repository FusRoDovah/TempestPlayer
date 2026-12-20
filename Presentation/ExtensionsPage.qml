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
        icon: "extension"
        title: qsTr("Plugins")
        details: root.extensions.refreshing ? qsTr("Loading...") : qsTr("%1 installed").arg(root.extensions.installedCount)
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
    SearchField {
        id: filter
        objectName: "pluginFilter"
        anchors { left: parent.left; top: header.bottom; leftMargin: Theme.lg; topMargin: Theme.lg }
        visible: !editor.isOpen && (root.extensions.repositories.length > 0 || root.extensions.installedCount > 0)
        width: 320
        placeholderText: qsTr("Filter plugins...")
        onTextChanged: root.extensions.searchText = text
    }

    ListView {
        id: list
        visible: !editor.isOpen
        anchors { left: parent.left; right: parent.right; top: filter.bottom; topMargin: Theme.md; bottom: parent.bottom; leftMargin: Theme.lg; rightMargin: Theme.md }
        clip: true
        spacing: Theme.sm
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}
        model: root.extensions.extensions
        // Keeps the place while downloads change the list. Counts from the top of
        // the header, which grows with each repository.
        property real kept: 0
        function restore(): void { contentY = originY + Math.min(kept, Math.max(0, contentHeight - height)); }
        onModelChanged: Qt.callLater(restore)
        onOriginYChanged: if (kept === 0) Qt.callLater(restore)
        onMovementEnded: kept = contentY - originY
        onContentYChanged: if (T.ScrollBar.vertical.pressed || moving) kept = contentY - originY

        header: Column {
            width: list.width - Theme.md
            bottomPadding: root.extensions.repositories.length > 0 ? Theme.md : 0
            spacing: Theme.sm

            Repeater {
                model: root.extensions.repositories
                Rectangle {
                    id: repository
                    required property var modelData
                    width: parent.width
                    height: 52
                    radius: Theme.radius
                    color: Theme.surfaceLowest
                    border.color: modelData.error !== "" ? Theme.dangerOutline : Theme.outlineVariant
                    RowLayout {
                        anchors { fill: parent; leftMargin: Theme.md; rightMargin: Theme.sm }
                        spacing: Theme.sm
                        Icon { name: repository.modelData.isFile ? "description" : "link"; color: repository.modelData.error !== "" ? Theme.danger : Theme.accent }
                        Column {
                            Layout.fillWidth: true
                            Text {
                                width: parent.width
                                text: repository.modelData.name
                                textFormat: Text.PlainText
                                elide: Text.ElideMiddle
                                font { family: Theme.mono; pixelSize: 12 }
                                color: Theme.text
                            }
                            Text {
                                width: parent.width
                                visible: text !== ""
                                text: repository.modelData.error !== "" ? repository.modelData.error
                                    : repository.modelData.unsupported > 0
                                    ? qsTr("%1 more are not shown: they are for manga or novels, or written in Dart.").arg(repository.modelData.unsupported) : ""
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                font { family: Theme.body; pixelSize: 12 }
                                color: repository.modelData.error !== "" ? Theme.danger : Theme.textMuted
                            }
                        }
                        IconButton {
                            label: qsTr("Remove this repository")
                            icon.name: "close"
                            onClicked: root.extensions.removeRepository(repository.modelData.address)
                        }
                    }
                }
            }
        }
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
                    onClicked: root.confirmDialog.ask(qsTr("Remove this plugin?"), qsTr("%1 and its settings are deleted.").arg(row.modelData.name),
                                                      qsTr("Remove"), () => root.extensions.remove(row.modelData.id))
                }
            }
        }
    }

    EmptyHint {
        anchors.centerIn: parent
        visible: !editor.isOpen && list.count === 0 && !root.extensions.refreshing
        icon: "extension"
        title: root.extensions.repositories.length === 0 && root.extensions.installedCount === 0 ? qsTr("No plugins yet") : qsTr("Nothing found")
        text: root.extensions.repositories.length === 0 && root.extensions.installedCount === 0
            ? qsTr("Add a repository of Mangayomi extensions to find video sources. TempestPlayer brings none of its own. Extensions are made by other people; only add those you trust and may use.") : ""
    }

    FileDialog {
        id: fileDialog
        title: qsTr("Choose a list of extensions")
        nameFilters: [qsTr("Mangayomi extensions") + " (*.json)", qsTr("All files") + " (*)"]
        onAccepted: {
            if (root.extensions.addRepository(selectedFile.toString()))
                addDialog.close();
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
            if (!invalid)
                close();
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
