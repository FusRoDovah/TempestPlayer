pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Lets the user say which anime the open season is.
Panel {
    id: root

    required property AnimeController anime
    required property SeriesController series

    objectName: "animeDialog"
    title: qsTr("Which anime is \"%1\"?").arg(series.title)
    width: Math.min(560, parent.width - 2 * Theme.md)
    onClosed: anime.clearSearch()

    function ask(): void {
        field.text = series.title + (series.season > 1 ? " " + series.season : "");
        open();
        anime.search(field.text);
        field.forceActiveFocus();
        field.selectAll();
    }

    SearchField {
        id: field
        Layout.fillWidth: true
        placeholderText: qsTr("Title, press Enter to search")
        maximumLength: 200
        onAccepted: root.anime.search(text)
        Keys.onEscapePressed: root.close()
    }
    Item {
        Layout.fillWidth: true
        implicitHeight: Math.min(340, root.parent.height - 280)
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
            delegate: T.AbstractButton {
                id: result
                required property var modelData
                readonly property string details: [modelData.format, modelData.year > 0 ? modelData.year : "",
                    modelData.episodes > 0 ? (modelData.episodes === 1 ? qsTr("1 episode") : qsTr("%1 episodes").arg(modelData.episodes)) : "",
                    modelData.otherTitle].filter(part => part !== "").join(" · ")
                width: results.width - Theme.md
                implicitHeight: 52
                leftPadding: Theme.md
                rightPadding: Theme.md
                focusPolicy: Qt.TabFocus
                Accessible.name: modelData.title + ", " + details
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                onClicked: {
                    root.anime.choose(modelData.id);
                    root.close();
                }
                background: Rectangle {
                    radius: Theme.radius
                    color: result.hovered ? Theme.surfaceHigh : "transparent"
                    border.width: Theme.borderWidth
                    border.color: result.visualFocus ? Theme.accent : Theme.outlineVariant
                }
                contentItem: Column {
                    topPadding: 7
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
                        width: parent.width
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                        text: result.details
                        font { family: Theme.body; pixelSize: 12 }
                        color: Theme.textMuted
                    }
                }
            }
        }
    }
    Flow {
        Layout.fillWidth: true
        layoutDirection: Qt.RightToLeft
        spacing: Theme.sm
        ActionButton { large: true; text: qsTr("Cancel"); onClicked: root.close() }
        ActionButton {
            large: true
            text: qsTr("Not an Anime")
            onClicked: {
                root.anime.dismiss();
                root.close();
            }
        }
        ActionButton {
            visible: root.anime.isChosen
            large: true
            text: qsTr("Decide Automatically")
            onClicked: {
                root.anime.decideAutomatically();
                root.close();
            }
        }
    }
}
