pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The Mangayomi repositories and extensions.
Item {
    id: root
    required property var extensions
    signal backRequested()
    property bool offering: false ///< Shows what the repositories offer.

    onVisibleChanged: if (visible) extensions.ensureCatalog()
    function goBack(): bool {
        if (!offering)
            return false;
        offering = false;
        extensions.repositoryFilter = "";
        extensions.searchText = "";
        search.clear();
        return true;
    }
    function add(): void {
        Qt.inputMethod.commit();
        invalid.visible = !extensions.addRepository(field.text);
        if (!invalid.visible)
            field.clear();
        field.focus = false;
    }

    Flickable {
        visible: !root.offering
        anchors.fill: parent
        contentHeight: column.height + Style.gap
        clip: true
        Column {
            id: column
            width: parent.width
            spacing: Style.gap
            PageTitle { width: parent.width; text: qsTr("Mangayomi extensions"); canGoBack: true; onBackRequested: root.backRequested() }
            Field {
                id: field
                width: parent.width
                placeholderText: qsTr("Address of a repository")
                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText
                onTextEdited: invalid.visible = false
                onAccepted: if (text.trim() !== "") root.add()
            }
            AppText { id: invalid; visible: false; text: qsTr("This is no address."); color: Style.danger }
            BigButton { width: parent.width; text: qsTr("Add Repository"); symbol: "add"; primary: true; enabled: field.text.trim() !== ""; onClicked: root.add() }
            Repeater {
                model: root.extensions.repositories
                ListRow {
                    id: repository
                    required property var modelData
                    width: column.width
                    title: modelData.title
                    details: modelData.error || (root.extensions.refreshing && modelData.count === 0 ? qsTr("Loading...") : qsTr("%1 extensions, %2 installed").arg(modelData.count).arg(modelData.installed))
                    detailsColor: modelData.error !== "" ? Style.danger : Style.textMuted
                    onClicked: { root.extensions.repositoryFilter = modelData.address; root.offering = true; }
                    BigButton { symbol: "delete"; Accessible.name: qsTr("Remove %1").arg(repository.modelData.title); onClicked: removal.ask(repository.modelData.title, qsTr("Its extensions are no longer offered. Installed ones stay."), () => root.extensions.removeRepository(repository.modelData.address)) }
                }
            }
            AppText { visible: root.extensions.installedCount > 0; text: qsTr("Installed"); font { family: Style.headline; pixelSize: 19 } }
            Repeater {
                model: root.extensions.installed
                ListRow {
                    id: installed
                    required property var modelData
                    width: column.width
                    title: modelData.name
                    details: [modelData.language, modelData.version, modelData.adult ? "18+" : ""].filter(part => part !== "").join(" · ")
                    onClicked: options.ask(modelData.id, modelData.name)
                    BigButton { visible: installed.modelData.update !== ""; enabled: !installed.modelData.busy; symbol: "upgrade"; Accessible.name: qsTr("Update"); onClicked: root.extensions.install(installed.modelData.id) }
                    BigButton { symbol: "delete"; Accessible.name: qsTr("Remove %1").arg(installed.modelData.name); onClicked: removal.ask(installed.modelData.name, qsTr("The extension and its settings are deleted."), () => root.extensions.remove(installed.modelData.id)) }
                }
            }
            Toggle { width: parent.width; text: qsTr("Adult extensions"); details: qsTr("Show extensions marked 18+."); checked: root.extensions.showAdult; onToggled: root.extensions.showAdult = checked }
        }
    }
    ColumnLayout {
        visible: root.offering
        anchors.fill: parent
        spacing: Style.gap
        PageTitle { Layout.fillWidth: true; text: qsTr("Extensions"); canGoBack: true; onBackRequested: root.goBack() }
        Field { id: search; Layout.fillWidth: true; placeholderText: qsTr("Search"); EnterKey.type: Qt.EnterKeySearch; onTextChanged: root.extensions.searchText = text; onAccepted: focus = false }
        ListView {
            id: offers
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: root.offering ? root.extensions.extensions : []
            delegate: ListRow {
                id: offer
                required property var modelData
                width: offers.width
                title: modelData.name
                details: [modelData.language, modelData.version, modelData.adult ? "18+" : ""].filter(part => part !== "").join(" · ")
                BigButton {
                    readonly property bool isNew: !offer.modelData.installed || offer.modelData.update !== ""
                    enabled: isNew && !offer.modelData.busy
                    symbol: offer.modelData.busy ? "hourglass_top" : !isNew ? "check" : offer.modelData.installed ? "upgrade" : "download"
                    Accessible.name: qsTr("Install %1").arg(offer.modelData.name)
                    onClicked: root.extensions.install(offer.modelData.id)
                }
            }
            AppText { anchors.centerIn: parent; visible: offers.count === 0; muted: true; text: root.extensions.refreshing ? qsTr("Loading...") : qsTr("Nothing here.") }
        }
        AppText {
            Layout.fillWidth: true
            visible: root.extensions.hiddenCount > 0
            muted: true
            text: qsTr("%1 more are hidden, because they are marked 18+ or in other languages.").arg(root.extensions.hiddenCount)
        }
    }
    OptionsSheet { id: options; extensions: root.extensions }
    Sheet {
        id: removal
        property string text
        property var action: null
        function ask(name: string, text: string, action: var): void { title = qsTr("Remove %1?").arg(name); removal.text = text; removal.action = action; open(); }
        contentSpacing: Style.gap
        AppText { width: parent.width; muted: true; text: removal.text }
        BigButton { width: parent.width; text: qsTr("Remove"); symbol: "delete"; onClicked: { removal.close(); removal.action(); } }
    }
}
