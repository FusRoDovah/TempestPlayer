pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The videos on the phone, by folder. They go on where they were left.
ColumnLayout {
    id: root
    required property var library
    required property var videos
    spacing: Style.gap

    Field {
        id: search
        Layout.fillWidth: true
        placeholderText: qsTr("Search")
        EnterKey.type: Qt.EnterKeySearch
        onTextChanged: root.videos.searchText = text
        onAccepted: { Qt.inputMethod.commit(); focus = false; }
    }
    ListView {
        id: list
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 4
        model: root.videos.videos
        section.property: "folderName"
        section.delegate: AppText { required property string section; topPadding: 8; bottomPadding: 4; text: section; font { family: Style.headline; pixelSize: 17 } }
        delegate: AbstractButton {
            id: row
            required property var model
            width: list.width
            height: 80
            Accessible.name: model.title
            background: Rectangle { radius: Style.radius; color: row.pressed ? Style.surfaceHigh : "transparent" }
            contentItem: Item {
                Rectangle {
                    id: picture
                    anchors.verticalCenter: parent.verticalCenter
                    width: 128; height: 72; radius: 6
                    clip: true
                    color: Style.surface
                    Text { anchors.centerIn: parent; visible: image.status !== Image.Ready; text: "movie"; font { family: Style.icons; pixelSize: 28 } color: Style.outline }
                    Image { id: image; anchors.fill: parent; source: root.library.artworkUrl(row.model.artworkKey); sourceSize: Qt.size(384, 216); fillMode: Image.PreserveAspectCrop; asynchronous: true }
                    Rectangle { visible: row.model.positionMs > 0; anchors.bottom: parent.bottom; height: 3; width: parent.width * row.model.positionMs / Math.max(1, row.model.durationMs); color: Style.accent }
                }
                Column {
                    anchors { left: picture.right; leftMargin: Style.gap; right: parent.right; verticalCenter: parent.verticalCenter }
                    AppText { width: parent.width; text: row.model.title; maximumLineCount: 2; elide: Text.ElideRight }
                    AppText { width: parent.width; muted: true; font.pixelSize: 13; wrapMode: Text.NoWrap; elide: Text.ElideRight; text: [Style.time(row.model.durationMs), row.model.details, row.model.watched ? qsTr("Watched") : ""].filter(part => part !== "").join(" · ") }
                }
            }
            onClicked: root.videos.open(model.source, model.title)
            onPressAndHold: menu.ask(model)
        }
    }

    Sheet {
        id: menu
        property string videoId
        property url source
        property bool watched
        function ask(video: var): void { title = video.title; videoId = video.videoId; source = video.source; watched = video.watched; open(); }
        BigButton { width: parent.width; symbol: "replay"; text: qsTr("Play from the start"); onClicked: { menu.close(); root.videos.startOver(menu.source, menu.title); } }
        BigButton { width: parent.width; symbol: "check"; text: menu.watched ? qsTr("Mark as not watched") : qsTr("Mark as watched"); onClicked: { menu.close(); root.videos.setWatched(menu.videoId, !menu.watched); } }
    }
}
