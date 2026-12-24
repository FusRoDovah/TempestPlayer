pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Finds any anime and changes its status on the user's list at AniList, also
// for those that are not in the library.
Panel {
    id: root

    required property AnimeController anime
    required property AnimeSyncController animeSync

    /// What a website calls the anime that is looked for, if there is one.
    property string streamed

    signal accountRequested()

    objectName: "animeListDialog"
    title: qsTr("Set the status on your AniList")
    width: Math.min(720, parent.width - 2 * Theme.md)
    onClosed: anime.clearSearch()

    function ask(text: string): void {
        streamed = text;
        field.text = anime.plainTitle(text);
        open();
        anime.search(field.text);
        field.forceActiveFocus();
    }

    SearchField {
        id: field
        Layout.fillWidth: true
        placeholderText: qsTr("Title, press Enter to search")
        maximumLength: 200
        onAccepted: root.anime.search(text)
        Keys.onEscapePressed: root.close()
    }
    RowLayout {
        Layout.fillWidth: true
        visible: !root.animeSync.hasList || root.animeSync.problem !== "" || !root.anime.online
        spacing: Theme.md
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: !root.animeSync.signedIn ? qsTr("To set a status, connect your AniList account first.")
                : !root.anime.online ? qsTr("Looking up anime is switched off in the settings.")
                : root.animeSync.problem !== "" ? root.animeSync.problem
                : root.animeSync.busy ? qsTr("Loading your list...") : qsTr("Your list is not loaded yet.")
            font { family: Theme.body; pixelSize: 13 }
            color: root.animeSync.problem !== "" ? Theme.danger : Theme.textMuted
        }
        ActionButton {
            readonly property bool needsSettings: !root.animeSync.signedIn || !root.anime.online
            visible: needsSettings || !root.animeSync.busy
            text: needsSettings ? qsTr("Open Settings") : qsTr("Try Again")
            icon.name: needsSettings ? "settings" : "refresh"
            onClicked: {
                if (needsSettings) {
                    root.close();
                    root.accountRequested();
                } else {
                    root.animeSync.syncNow();
                }
            }
        }
    }
    Item {
        Layout.fillWidth: true
        implicitHeight: Math.min(380, root.parent.height - 280)
        Text {
            anchors.centerIn: parent
            width: parent.width
            visible: results.count === 0
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: root.anime.searchState === AnimeController.Searching ? qsTr("Searching...")
                : root.anime.searchState === AnimeController.SearchFailed ? qsTr("AniList could not be reached.")
                : root.anime.searchState === AnimeController.Searched ? qsTr("Nothing found. Try another title, for example the Japanese one.") : ""
            font { family: Theme.body; pixelSize: 14 }
            color: Theme.textMuted
        }
        ListView {
            id: results
            anchors.fill: parent
            clip: true
            spacing: Theme.xs
            boundsBehavior: Flickable.StopAtBounds
            T.ScrollBar.vertical: Scroller {}
            model: root.anime.results
            delegate: Rectangle {
                id: result
                required property var modelData
                property int wanted: 0
                property int progress: 0
                function read(): void {
                    wanted = root.animeSync.statusOf(modelData.id);
                    progress = root.animeSync.progressOf(modelData.id);
                }
                Component.onCompleted: read()
                Connections {
                    target: root.animeSync
                    function onSeasonChanged() { result.read(); }
                }
                width: results.width - Theme.md
                implicitHeight: 56
                radius: Theme.radius
                color: "transparent"
                border.width: Theme.borderWidth
                border.color: Theme.outlineVariant
                RowLayout {
                    anchors { fill: parent; leftMargin: Theme.md; rightMargin: Theme.sm }
                    spacing: Theme.md
                    Column {
                        Layout.fillWidth: true
                        spacing: 2
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            textFormat: Text.PlainText
                            text: result.modelData.title
                            font { family: Theme.body; pixelSize: 14; weight: Font.Medium }
                            color: Theme.text
                        }
                        Text {
                            readonly property int episodes: result.modelData.episodes
                            width: parent.width
                            elide: Text.ElideRight
                            textFormat: Text.PlainText
                            text: [result.modelData.format, result.modelData.year > 0 ? result.modelData.year : "",
                                   result.wanted !== AnimeSyncController.NotListed && episodes > 0 ? qsTr("%1 / %2 episodes").arg(result.progress).arg(episodes)
                                   : episodes === 1 ? qsTr("1 episode") : episodes > 0 ? qsTr("%1 episodes").arg(episodes) : "",
                                   result.modelData.otherTitle].filter(part => part !== "").join(" · ")
                            font { family: Theme.body; pixelSize: 12 }
                            color: Theme.textMuted
                        }
                    }
                    StatusBox {
                        enabled: root.animeSync.hasList
                        opacity: enabled ? 1 : 0.4
                        wanted: result.wanted
                        onChosen: status => {
                            if (root.streamed !== "" && status !== AnimeSyncController.NotListed)
                                root.anime.rememberStreamed(root.streamed, result.modelData.id, result.modelData.episodes);
                            root.animeSync.setStatusOf(result.modelData.id, status, result.modelData.episodes);
                        }
                    }
                }
            }
        }
    }
    ActionButton {
        Layout.alignment: Qt.AlignRight
        large: true
        text: qsTr("Close")
        onClicked: root.close()
    }
}
