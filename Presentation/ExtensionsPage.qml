pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Templates as T

// The page of the Mangayomi plugin: where extensions come from, which are
// installed, and which are offered.
Item {
    id: root

    required property ExtensionController extensions
    required property ConfirmDialog confirmDialog
    signal catalogRequested(string id)
    signal backRequested()

    onVisibleChanged: if (visible) extensions.ensureCatalog()

    /// Whether Browse Online can show an installed extension now.
    function canBrowse(extension: var): bool {
        return extensions.mangayomiOn && (!extension.adult || extensions.showAdult);
    }
    function addRepository(text: string): void {
        addField.invalid = !extensions.addRepository(text);
        if (!addField.invalid)
            addField.text = "";
    }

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
        canGoBack: true
        onBackRequested: root.backRequested()
        title: qsTr("Mangayomi")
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
    }

    Flickable {
        id: page
        objectName: "mangayomiPage"
        visible: !editor.isOpen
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
                text: root.extensions.mangayomiOn
                    ? qsTr("Watch films and series from websites through Mangayomi extensions (JavaScript ones for anime; those for manga and novels are left out). TempestPlayer comes without any repository: add the index of one you trust. Extensions are made by other people; only add those you trust and may use.")
                    : qsTr("The Mangayomi plugin is switched off, so Browse Online shows none of its extensions. Switch it on under Plugins. Repositories and installed extensions stay.")
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font { family: Theme.body; pixelSize: 14 }
                color: Theme.textMuted
            }

            // --- Repositories ---
            SectionTitle { text: qsTr("Repositories") }
            Repeater {
                id: repositoryList
                objectName: "repositoryList"
                model: root.extensions.repositories
                delegate: Card {
                    id: repository
                    required property var modelData
                    height: 64
                    border.width: Theme.borderWidth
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
                                text: repository.modelData.name
                                textFormat: Text.PlainText
                                elide: Text.ElideMiddle
                                font { family: Theme.mono; pixelSize: 12 }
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
                        }
                        ActionButton {
                            primary: true
                            enabled: repository.modelData.count > 0
                            text: qsTr("Extensions")
                            icon.name: "extension"
                            onClicked: repositoryDialog.ask(repository.modelData.address)
                        }
                        ActionButton {
                            danger: true
                            text: qsTr("Remove")
                            icon.name: "delete"
                            Accessible.name: qsTr("Remove %1").arg(repository.modelData.title)
                            onClicked: root.confirmDialog.ask(qsTr("Remove this repository?"),
                                                              qsTr("Its extensions are no longer offered. Installed ones stay."),
                                                              qsTr("Remove"), () => root.extensions.removeRepository(repository.modelData.address))
                        }
                    }
                }
            }
            Hint {
                visible: repositoryList.count === 0
                text: qsTr("No repository yet. Add the address of a Mangayomi anime index, an \"Add to Mangayomi\" link, or a .json file on this computer.")
            }
            RowLayout {
                width: parent.width
                spacing: Theme.sm
                SearchField {
                    id: addField
                    objectName: "repositoryAddress"
                    property bool invalid: false
                    Layout.fillWidth: true
                    implicitHeight: 36
                    iconName: "add_link"
                    font { family: Theme.mono; pixelSize: 13 }
                    inputMethodHints: Qt.ImhUrlCharactersOnly
                    placeholderText: qsTr("https://.../anime_index.json, or a file on this computer")
                    Accessible.name: qsTr("Address of a repository")
                    onTextChanged: invalid = false
                    onAccepted: if (text.trim() !== "") root.addRepository(text)
                }
                ActionButton { large: true; text: qsTr("Choose File..."); icon.name: "folder_open"; onClicked: fileDialog.open() }
                ActionButton {
                    large: true
                    enabled: addField.text.trim() !== ""
                    text: qsTr("Add")
                    icon.name: "add"
                    onClicked: root.addRepository(addField.text)
                }
            }
            Hint {
                visible: addField.invalid
                text: qsTr("This is neither an address nor a file.")
                color: Theme.danger
            }

            // --- Installed ---
            SectionTitle { text: qsTr("Installed (%1)").arg(root.extensions.installedCount) }
            Repeater {
                id: installedList
                objectName: "installedList"
                model: root.extensions.installed
                delegate: Card {
                    id: row
                    required property var modelData
                    height: 64
                    RowLayout {
                        anchors { fill: parent; leftMargin: Theme.md; rightMargin: Theme.md }
                        spacing: Theme.md
                        CoverArt {
                            implicitWidth: 36; implicitHeight: 36
                            placeholder: "extension"
                            source: row.modelData.icon
                        }
                        ExtensionText { Layout.fillWidth: true; extension: row.modelData }
                        ActionButton {
                            visible: row.modelData.update !== ""
                            enabled: !row.modelData.busy
                            text: row.modelData.busy ? qsTr("Updating...") : qsTr("Update to %1").arg(row.modelData.update)
                            icon.name: "upgrade"
                            onClicked: root.extensions.install(row.modelData.id)
                        }
                        ActionButton {
                            highlighted: true
                            enabled: root.canBrowse(row.modelData)
                            text: qsTr("Browse")
                            icon.name: "travel_explore"
                            onClicked: root.catalogRequested(row.modelData.id)
                        }
                        ActionButton {
                            text: qsTr("Options")
                            icon.name: "tune"
                            onClicked: {
                                optionsDialog.extensionId = row.modelData.id;
                                optionsDialog.extensionName = row.modelData.name;
                                optionsDialog.open();
                            }
                        }
                        ActionButton {
                            visible: row.modelData.own
                            text: qsTr("Edit")
                            icon.name: "edit"
                            onClicked: editor.edit(row.modelData.id)
                        }
                        ActionButton {
                            danger: true
                            text: qsTr("Remove")
                            icon.name: "delete"
                            Accessible.name: qsTr("Remove %1").arg(row.modelData.name)
                            onClicked: root.confirmDialog.ask(qsTr("Remove this extension?"), qsTr("%1 and its settings are deleted.").arg(row.modelData.name),
                                                              qsTr("Remove"), () => root.extensions.remove(row.modelData.id))
                        }
                    }
                }
            }
            Hint {
                visible: installedList.count === 0
                text: root.extensions.repositories.length > 0 ? qsTr("Nothing installed yet. Open the extensions of a repository to install some.")
                                                              : qsTr("Nothing installed yet. Add a repository first, or write your own.")
            }

            // --- Options ---
            SectionTitle { text: qsTr("Options") }
            Card {
                height: options.implicitHeight + 2 * Theme.lg
                ColumnLayout {
                    id: options
                    x: Theme.lg; y: Theme.lg
                    width: parent.width - 2 * Theme.lg
                    spacing: Theme.sm

                    Toggle {
                        objectName: "adultSwitch"
                        Layout.fillWidth: true
                        text: qsTr("Adult extensions")
                        checked: root.extensions.showAdult
                        onToggled: root.extensions.showAdult = checked
                    }
                    Hint {
                        Layout.fillWidth: true
                        text: qsTr("Show extensions marked 18+ in repositories and in Browse Online.")
                    }
                    Rectangle { Layout.fillWidth: true; Layout.topMargin: Theme.sm; Layout.bottomMargin: Theme.sm; implicitHeight: Theme.borderWidth; color: Theme.outlineVariant }
                    Text {
                        text: qsTr("Languages")
                        font { family: Theme.body; pixelSize: 14 }
                        color: Theme.text
                    }
                    Hint {
                        Layout.fillWidth: true
                        text: qsTr("Only extensions in the chosen languages are offered in repositories. Those for all languages always are, and installed ones stay.")
                    }
                    Flow {
                        objectName: "languageChoices"
                        Layout.fillWidth: true
                        spacing: Theme.xs
                        ActionButton {
                            active: root.extensions.languages.length === 0
                            text: qsTr("All languages")
                            onClicked: root.extensions.languages = []
                        }
                        Repeater {
                            model: root.extensions.availableLanguages
                            ActionButton {
                                required property var modelData
                                readonly property bool chosen: root.extensions.languages.includes(modelData.value)
                                active: chosen
                                text: modelData.text
                                onClicked: root.extensions.languages = chosen
                                    ? root.extensions.languages.filter(code => code !== modelData.value)
                                    : root.extensions.languages.concat([modelData.value])
                            }
                        }
                    }
                }
            }
        }
    }

    ExtensionOptions { id: optionsDialog; objectName: "pluginOptions"; extensions: root.extensions }

    // What one repository offers.
    Panel {
        id: repositoryDialog
        objectName: "repositoryDialog"
        property string address: ""
        readonly property var repository: root.extensions.repositories.find(entry => entry.address === address) ?? null
        title: qsTr("Extensions of the repository")
        width: Math.min(640, parent.width - 2 * Theme.lg)

        function ask(address: string): void {
            repositoryDialog.address = address;
            filter.text = "";
            root.extensions.searchText = "";
            root.extensions.repositoryFilter = address;
            open();
            filter.forceActiveFocus();
        }
        onClosed: {
            root.extensions.repositoryFilter = "";
            root.extensions.searchText = "";
        }

        Text {
            Layout.fillWidth: true
            text: repositoryDialog.repository?.name ?? ""
            textFormat: Text.PlainText
            elide: Text.ElideMiddle
            font { family: Theme.mono; pixelSize: 12 }
            color: Theme.text
        }
        SearchField {
            id: filter
            objectName: "pluginFilter"
            Layout.fillWidth: true
            implicitHeight: 36
            placeholderText: qsTr("Filter by name or language")
            onTextChanged: root.extensions.searchText = text
            Keys.onEscapePressed: event => {
                if (text === "") {
                    repositoryDialog.close();
                } else {
                    clear();
                    event.accepted = true;
                }
            }
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: {
                const repository = repositoryDialog.repository;
                if (!repository)
                    return "";
                return [qsTr("%1 extensions TempestPlayer can run").arg(repository.count),
                        repository.unsupported > 0 ? qsTr("%1 for manga, novels or Dart left out").arg(repository.unsupported) : "",
                        root.extensions.hiddenCount > 0 ? qsTr("%1 hidden by the options").arg(root.extensions.hiddenCount) : ""]
                    .filter(part => part !== "").join(" · ");
            }
            font { family: Theme.body; pixelSize: 12 }
            color: Theme.textMuted
        }
        ListView {
            id: offered
            objectName: "offeredList"
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(80, Math.min(contentHeight, 440))
            clip: true
            spacing: Theme.sm
            boundsBehavior: Flickable.StopAtBounds
            T.ScrollBar.vertical: Scroller {}
            model: repositoryDialog.opened ? root.extensions.extensions : []
            // Keeps the place while installing changes the list.
            property real kept: 0
            function restore(): void { contentY = originY + Math.min(kept, Math.max(0, contentHeight - height)); }
            onModelChanged: Qt.callLater(restore)
            onMovementEnded: kept = contentY - originY
            onContentYChanged: if (T.ScrollBar.vertical.pressed || moving) kept = contentY - originY

            delegate: Card {
                id: entry
                required property var modelData
                width: offered.width - Theme.md
                height: 60
                RowLayout {
                    anchors { fill: parent; leftMargin: Theme.md; rightMargin: Theme.md }
                    spacing: Theme.md
                    ExtensionText { Layout.fillWidth: true; extension: entry.modelData }
                    Text {
                        visible: entry.modelData.installed && entry.modelData.update === ""
                        text: qsTr("INSTALLED")
                        font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.4 }
                        color: Theme.success
                    }
                    ActionButton {
                        visible: !entry.modelData.installed || entry.modelData.update !== ""
                        primary: true
                        enabled: !entry.modelData.busy
                        text: entry.modelData.busy ? qsTr("Installing...")
                            : entry.modelData.installed ? qsTr("Update to %1").arg(entry.modelData.update) : qsTr("Install")
                        icon.name: entry.modelData.installed ? "upgrade" : "download"
                        onClicked: root.extensions.install(entry.modelData.id)
                    }
                }
            }
            Text {
                anchors.centerIn: parent
                visible: offered.count === 0
                text: filter.text !== "" ? qsTr("Nothing found") : qsTr("The options hide all of them.")
                font { family: Theme.body; pixelSize: 13 }
                color: Theme.textMuted
            }
        }
        ActionButton {
            Layout.alignment: Qt.AlignRight
            large: true
            text: qsTr("Close")
            onClicked: repositoryDialog.close()
        }
    }

    FileDialog {
        id: fileDialog
        title: qsTr("Choose a list of extensions")
        nameFilters: [qsTr("Mangayomi extensions") + " (*.json)", qsTr("All files") + " (*)"]
        onAccepted: root.addRepository(selectedFile.toString())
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
    // Name, an 18+ mark, and language, version and website below.
    component ExtensionText: Column {
        id: info
        required property var extension
        spacing: 2
        Row {
            width: parent.width
            spacing: Theme.sm
            Text {
                width: Math.min(implicitWidth, parent.width - (adultTag.visible ? adultTag.width + Theme.sm : 0))
                text: info.extension.name
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font { family: Theme.headline; pixelSize: 15; variableAxes: ({ "wght": 600 }) }
                color: Theme.text
            }
            Text {
                id: adultTag
                anchors.verticalCenter: parent.verticalCenter
                visible: info.extension.adult
                text: "18+"
                font { family: Theme.mono; pixelSize: 11 }
                color: Theme.danger
            }
        }
        Text {
            width: parent.width
            text: [info.extension.language.toUpperCase(), info.extension.version !== "" ? "v" + info.extension.version : "", info.extension.website]
                .filter(part => part !== "").join(" · ")
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font { family: Theme.mono; pixelSize: 11 }
            color: Theme.textMuted
        }
    }
}
