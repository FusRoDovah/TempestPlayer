pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

Item {
    id: root

    required property VideoController videos
    required property LibraryController library
    signal addFolderRequested()

    PageHeader {
        id: header
        width: parent.width
        title: qsTr("Video Library")
        TabStrip {
            id: tabs
            anchors.verticalCenter: parent.verticalCenter
            visible: root.videos.total > 0
            options: [
                { value: VideoController.All, text: qsTr("All") },
                { value: VideoController.InProgress, text: qsTr("In Progress") },
                { value: VideoController.Unwatched, text: qsTr("Unwatched") },
                { value: VideoController.Watched, text: qsTr("Watched") }
            ]
            current: root.videos.filter
            onSelected: value => root.videos.filter = value
        }
    }

    // Beside the filter, or below the header if there is no room.
    SearchField {
        id: search
        readonly property bool inHeader: root.width >= 800
        visible: root.videos.total > 0
        x: inHeader ? root.width - tabs.width - width - Theme.lg - Theme.sm : Theme.lg
        y: inHeader ? (header.height - height) / 2 : header.height + Theme.md
        width: inHeader ? 240 : root.width - 2 * Theme.lg
        placeholderText: qsTr("Search videos...")
        onTextChanged: root.videos.searchText = text
    }

    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: search.visible && !search.inHeader ? search.bottom : header.bottom; bottom: parent.bottom; leftMargin: Theme.lg; rightMargin: Theme.md }
        clip: true
        spacing: Theme.sm
        topMargin: Theme.sm
        bottomMargin: Theme.lg
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}
        model: root.videos.videos

        section.property: "folder"
        section.delegate: Item {
            id: folder
            required property string section
            // Counted again whenever the list changes.
            readonly property int count: list.count >= 0 ? root.videos.countIn(section) : 0
            width: list.width - Theme.md
            height: 68
            Column {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom; bottomMargin: Theme.xs }
                Text {
                    text: folder.count === 1 ? qsTr("1 VIDEO") : qsTr("%1 VIDEOS").arg(folder.count)
                    font { family: Theme.mono; pixelSize: 11 }
                    color: Theme.accent
                }
                Text {
                    width: parent.width
                    text: folder.section.split("/").pop()
                    elide: Text.ElideRight
                    font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                    color: Theme.text
                }
            }
        }
        delegate: VideoRow {
            id: row
            width: list.width - Theme.md
            artwork: root.library.artworkUrl(artworkKey)
            onClicked: root.videos.open(source, title)
            onMenuRequested: position => menu.openFor(row, position)
        }
    }
    VideoMenu { id: menu; videos: root.videos }

    EmptyHint {
        id: hint
        anchors.centerIn: parent
        visible: list.count === 0
        icon: "movie"
        title: root.videos.total > 0 ? qsTr("Nothing found") : root.library.scanning ? qsTr("Looking for videos...") : qsTr("No videos yet")
        text: root.videos.total > 0 ? qsTr("No video matches the search and filter.")
                                    : qsTr("Add a folder, and the videos inside it appear here.")
    }
    ActionButton {
        anchors { horizontalCenter: parent.horizontalCenter; top: hint.bottom; topMargin: Theme.md }
        visible: hint.visible && root.videos.total === 0
        large: true
        highlighted: true
        text: qsTr("Add Library Folder")
        icon.name: "create_new_folder"
        onClicked: root.addFolderRequested()
    }
}
