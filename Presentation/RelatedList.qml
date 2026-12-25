pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// What belongs to the title that is open in the catalog.
ColumnLayout {
    id: root
    required property RelatedController related
    signal searchRequested(string title)
    spacing: Theme.sm

    RowLayout {
        visible: root.related.page !== ""
        Layout.rightMargin: Theme.md
        Text {
            Layout.fillWidth: true
            text: root.related.title
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font { family: Theme.mono; pixelSize: 12 }
            color: Theme.textMuted
        }
        ActionButton {
            text: "AniList"
            Accessible.name: qsTr("Open the page at %1").arg("AniList")
            icon.name: "open_in_new"
            onClicked: Qt.openUrlExternally(root.related.page)
        }
    }
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        text: root.related.state === RelatedController.Loading ? qsTr("Looking for related titles...")
            : root.related.state === RelatedController.NothingFound ? qsTr("No related titles were found.")
            : root.related.state === RelatedController.Failed ? qsTr("AniList did not answer.") : ""
        wrapMode: Text.Wrap
        font { family: Theme.body; pixelSize: 14 }
        color: root.related.state === RelatedController.Failed ? Theme.danger : Theme.textMuted
    }
    ActionButton {
        visible: root.related.state === RelatedController.Failed
        text: qsTr("Try Again")
        icon.name: "refresh"
        onClicked: root.related.load()
    }
    ListView {
        id: list
        objectName: "relatedTitles"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: Theme.xs
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}
        model: root.related.titles
        delegate: RelatedRow {
            width: list.width - Theme.md
            // Manga and light novels are nothing to look for here.
            onClicked: modelData.isAnime ? root.searchRequested(modelData.title) : Qt.openUrlExternally(modelData.page)
        }
    }
}
