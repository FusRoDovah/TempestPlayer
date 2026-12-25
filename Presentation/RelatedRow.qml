import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// One title of a RelatedController, with a way to its page at AniList.
T.AbstractButton {
    id: root
    required property var modelData
    /// What a click does is for the page to say; empty for nothing special.
    property string mark
    height: 72
    focusPolicy: Qt.TabFocus
    Accessible.name: [modelData.relation, modelData.title, modelData.details, mark].filter(part => part !== "").join(", ")
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.width: Theme.borderWidth
        border.color: root.hovered || root.visualFocus ? Theme.accent : Theme.outlineVariant
    }
    contentItem: RowLayout {
        spacing: Theme.sm
        CoverArt { Layout.leftMargin: Theme.sm; implicitWidth: 40; implicitHeight: 56; placeholder: root.modelData.isAnime ? "movie" : "menu_book"; source: root.modelData.picture }
        Column {
            Layout.fillWidth: true
            Line { text: root.modelData.relation; font { family: Theme.mono; pixelSize: 11 } color: Theme.accent }
            Line { text: root.modelData.title; font { family: Theme.body; pixelSize: 14 } color: Theme.text }
            Line { text: [root.modelData.details, root.mark].filter(part => part !== "").join(" · "); font { family: Theme.mono; pixelSize: 11 } color: Theme.textMuted }
        }
        IconButton {
            Layout.rightMargin: Theme.sm
            visible: root.modelData.page !== ""
            label: qsTr("Open at AniList")
            icon.name: "open_in_new"
            onClicked: Qt.openUrlExternally(root.modelData.page)
        }
    }

    component Line: Text {
        width: parent.width
        textFormat: Text.PlainText
        elide: Text.ElideRight
    }
}
