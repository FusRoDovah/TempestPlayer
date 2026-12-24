pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects
import QtQuick.Templates as T

Item {
    id: root

    required property LibraryController library
    required property HistoryController history
    required property VideoController videos
    signal openRequested()
    signal pageRequested(string page)
    signal searchRequested(string text)

    readonly property bool isEmpty: recent.count === 0 && added.count === 0 && started.count === 0

    component SectionTitle: Item {
        id: section
        required property string title
        required property string linkText
        signal linkActivated()
        width: parent.width
        height: 28
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: section.title
            font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
            color: Theme.text
        }
        T.AbstractButton {
            id: link
            focusPolicy: Qt.TabFocus
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            implicitWidth: linkLabel.implicitWidth
            implicitHeight: 24
            Accessible.name: section.linkText
            Accessible.role: Accessible.Link
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            onClicked: section.linkActivated()
            contentItem: Text {
                id: linkLabel
                verticalAlignment: Text.AlignVCenter
                text: section.linkText
                font { family: Theme.mono; pixelSize: 11; underline: link.hovered || link.visualFocus }
                color: Theme.accent
            }
        }
    }

    Rectangle {
        id: header
        visible: !root.isEmpty
        width: parent.width
        height: 64
        color: Theme.surfaceLowest
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: Theme.borderWidth; color: Theme.outlineVariant }
        SearchField {
            anchors { left: parent.left; leftMargin: Theme.lg; verticalCenter: parent.verticalCenter }
            width: Math.min(576, openButton.x - x - Theme.md)
            placeholderText: qsTr("Search your music...")
            onAccepted: {
                root.searchRequested(text);
                clear();
            }
        }
        ActionButton {
            id: openButton
            anchors { right: parent.right; rightMargin: Theme.lg; verticalCenter: parent.verticalCenter }
            large: true
            text: qsTr("Open File")
            icon.name: "folder_open"
            onClicked: root.openRequested()
        }
    }

    Flickable {
        id: scroll
        visible: !root.isEmpty
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        contentHeight: sections.height + 2 * Theme.lg
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}

        Column {
            id: sections
            x: Theme.lg; y: Theme.lg
            width: scroll.width - 2 * Theme.lg
            spacing: Theme.md

            SectionTitle {
                visible: started.count > 0
                title: qsTr("Continue Watching")
                linkText: qsTr("View All Videos")
                onLinkActivated: root.pageRequested("videos")
            }
            Grid {
                id: startedGrid
                visible: started.count > 0
                width: parent.width
                columns: Math.max(2, Math.min(4, Math.floor(width / 300)))
                spacing: Theme.md
                Repeater {
                    id: started
                    model: root.videos.unfinished
                    VideoCard {
                        required property int index
                        required property url source
                        required property string artworkKey
                        required property string folderName
                        required property string details
                        required property real durationMs
                        required property real positionMs
                        subtitle: [folderName, details].filter(part => part !== "").join(" · ")
                        badge: Theme.formatTime(positionMs) + " / " + Theme.formatTime(durationMs)
                        progress: positionMs / Math.max(1, durationMs)
                        // One full row.
                        visible: index < startedGrid.columns
                        width: (startedGrid.width - (startedGrid.columns - 1) * startedGrid.spacing) / startedGrid.columns
                        artwork: root.library.artworkUrl(artworkKey)
                        onClicked: root.videos.open(source, title)
                    }
                }
            }
            Item { width: 1; height: Theme.sm; visible: started.count > 0 }
            SectionTitle {
                visible: recent.count > 0
                title: qsTr("Recently Played")
                linkText: qsTr("Full History")
                onLinkActivated: root.pageRequested("history")
            }
            Grid {
                id: recentGrid
                readonly property real cardWidth: (width - (columns - 1) * spacing) / columns
                visible: recent.count > 0
                width: parent.width
                columns: Math.max(3, Math.min(6, Math.floor(width / 220)))
                spacing: Theme.md
                Repeater {
                    id: recent
                    model: root.history.recentTracks
                    GroupCard {
                        required property int index
                        required property string artist
                        required artists
                        required property string quality
                        required property string artworkKey
                        // One full row.
                        visible: index < recentGrid.columns
                        width: recentGrid.cardWidth
                        height: width + 46
                        details: [artist, quality].filter(part => part !== "").join(" · ")
                        artwork: root.library.artworkUrl(artworkKey)
                        placeholder: "music_note"
                        onClicked: root.history.playRecent(index)
                    }
                }
            }
            Item { width: 1; height: Theme.sm; visible: recent.count > 0 }
            SectionTitle {
                visible: added.count > 0
                title: qsTr("Recently Added")
                linkText: qsTr("Browse Music")
                onLinkActivated: root.pageRequested("music")
            }
            Grid {
                id: addedGrid
                visible: added.count > 0
                width: parent.width
                columns: width > 700 ? 2 : 1
                spacing: Theme.md
                Repeater {
                    id: added
                    model: root.history.recentAlbums
                    CardRow {
                        required property int index
                        required property string groupId
                        required property string subtitle
                        required property bool variousArtists
                        required property int trackCount
                        required property string artworkKey
                        visible: index < 6
                        width: (addedGrid.width - (addedGrid.columns - 1) * addedGrid.spacing) / addedGrid.columns
                        details: [variousArtists ? qsTr("Various Artists") : subtitle,
                                  trackCount === 1 ? qsTr("1 track") : qsTr("%1 tracks").arg(trackCount)]
                                 .filter(part => part !== "").join(" · ")
                        artists: variousArtists ? [] : [subtitle]
                        iconName: "album"
                        artwork: root.library.artworkUrl(artworkKey)
                        reorderable: false
                        removable: false
                        position: index
                        total: added.count
                        onClicked: {
                            root.library.showAlbum(groupId);
                            root.pageRequested("music");
                        }
                    }
                }
            }
        }
    }

    Column {
        anchors.centerIn: parent
        visible: root.isEmpty
        spacing: Theme.md

        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 150; height: 110
            source: "Images/slime.svg"
            sourceSize: Qt.size(300, 220)
            layer.enabled: Theme.tempest
            layer.effect: MultiEffect { colorization: 1.0; colorizationColor: Theme.accent }
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Nothing here yet")
            font { family: Theme.headline; pixelSize: 24; variableAxes: ({ "wght": 700 }); letterSpacing: -0.25 }
            color: Theme.text
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Open a music or video file, or drop one anywhere in this window.")
            font { family: Theme.body; pixelSize: 14 }
            color: Theme.textMuted
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Theme.sm
            ActionButton {
                large: true
                highlighted: true
                text: qsTr("Open File")
                icon.name: "folder_open"
                onClicked: root.openRequested()
            }
            ActionButton {
                large: true
                text: qsTr("Set Up Your Music")
                icon.name: "library_music"
                onClicked: root.pageRequested("music")
            }
        }
    }
}
