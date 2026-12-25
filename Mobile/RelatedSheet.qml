pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// Sequels, films and other titles that belong to the one that is open.
Sheet {
    id: root
    required property var related
    signal searchRequested(string title)
    // As in RelatedController.
    readonly property int loading: 1
    readonly property int found: 2
    readonly property int nothingFound: 3
    readonly property int failed: 4

    // What was found, to notice a mix-up.
    title: related.state === found ? qsTr("Related to %1").arg(related.title) : qsTr("Related Titles")
    contentSpacing: 8
    onAboutToShow: related.load()

    BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; palette.dark: Style.accent; running: root.related.state === root.loading; visible: running }
    AppText {
        width: parent.width
        visible: text !== ""
        muted: true
        text: root.related.state === root.nothingFound ? qsTr("No related titles were found.")
            : root.related.state === root.failed ? qsTr("AniList did not answer.") : ""
    }
    BigButton { visible: root.related.state === root.failed; symbol: "refresh"; text: qsTr("Try Again"); onClicked: root.related.load() }
    Repeater {
        model: root.related.titles
        AbstractButton {
            id: row
            required property var modelData
            width: parent.width
            implicitHeight: Math.max(80, lines.height + 16)
            Accessible.name: [modelData.relation, modelData.title, modelData.details].join(", ")
            background: Rectangle { radius: Style.radius; color: row.pressed ? Style.outline : Style.surfaceHigh }
            contentItem: Item {
                Rectangle {
                    id: picture
                    anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
                    width: 46; height: 64; radius: 6
                    color: Style.surface
                    Text { anchors.centerIn: parent; visible: image.status !== Image.Ready; text: row.modelData.isAnime ? "movie" : "menu_book"; font { family: Style.icons; pixelSize: 24 } color: Style.outline }
                    Image { id: image; anchors.fill: parent; source: row.modelData.picture; sourceSize: Qt.size(138, 192); fillMode: Image.PreserveAspectCrop; asynchronous: true }
                }
                Column {
                    id: lines
                    anchors { left: picture.right; leftMargin: 10; right: page.left; verticalCenter: parent.verticalCenter }
                    AppText { width: parent.width; text: row.modelData.relation; color: Style.accent; font.pixelSize: 13 }
                    AppText { width: parent.width; text: row.modelData.title; maximumLineCount: 2; elide: Text.ElideRight; font.pixelSize: 15 }
                    AppText { width: parent.width; visible: text !== ""; text: row.modelData.details; muted: true; font.pixelSize: 13 }
                }
                BigButton {
                    id: page
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    visible: row.modelData.page !== ""
                    symbol: "open_in_new"
                    Accessible.name: qsTr("Open at %1").arg("AniList")
                    onClicked: Qt.openUrlExternally(row.modelData.page)
                }
            }
            // Manga and light novels are nothing to look for here.
            onClicked: {
                if (!modelData.isAnime)
                    return Qt.openUrlExternally(modelData.page);
                const title = modelData.title;
                root.close();
                root.searchRequested(title);
            }
        }
    }
}
