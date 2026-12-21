import QtQuick
import QtQuick.Effects

Rectangle {
    id: root

    required property string page
    required property bool hasVideo
    property bool hasSpotify: false
    signal pageRequested(string page)

    implicitWidth: 256
    color: Theme.surfaceLowest

    Rectangle {
        anchors { top: parent.top; bottom: parent.bottom; right: parent.right }
        width: 1
        color: Theme.outlineVariant
    }

    // Scrolls if the window is too low for all entries.
    Flickable {
        anchors.fill: parent
        contentHeight: entries.height + 2 * Theme.md
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: entries
            x: Theme.md; y: Theme.md
            width: root.width - 2 * Theme.md
            spacing: Theme.lg

            Row {
                x: Theme.xs
                spacing: Theme.sm

                Rectangle {
                    width: 36; height: 36
                    radius: Theme.radiusLarge
                    color: Theme.surfaceHigh
                    border.color: Theme.accent
                    Image {
                        anchors.centerIn: parent
                        width: 20; height: 20
                        sourceSize: Qt.size(40, 40)
                        source: "Images/logo.svg"
                        layer.enabled: Theme.tempest
                        layer.effect: MultiEffect { colorization: 1.0; colorizationColor: Theme.accent }
                    }
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    Text {
                        text: "TempestPlayer"
                        font { family: Theme.headline; pixelSize: 15; variableAxes: ({ "wght": 600 }) }
                        color: Theme.text
                    }
                    Text {
                        text: "WINDOWS v" + Qt.application.version
                        font { family: Theme.mono; pixelSize: 11 }
                        color: Theme.accent
                    }
                }
            }

            Column {
                width: parent.width
                spacing: Theme.xs

                NavItem {
                    text: qsTr("Home"); icon.name: "home"
                    current: root.page === "home"
                    onClicked: root.pageRequested("home")
                }
                NavItem {
                    text: qsTr("Music"); icon.name: "library_music"
                    current: root.page === "music" || root.page === "artist"
                    onClicked: root.pageRequested("music")
                }
                NavItem {
                    text: qsTr("Videos"); icon.name: "movie"
                    current: root.page === "videos"
                    onClicked: root.pageRequested("videos")
                }
                NavItem {
                    text: qsTr("Anime"); icon.name: "auto_awesome"
                    current: root.page === "anime"
                    onClicked: root.pageRequested("anime")
                }
                NavItem {
                    text: qsTr("Playlists"); icon.name: "playlist_play"
                    current: root.page === "playlists"
                    onClicked: root.pageRequested("playlists")
                }
                NavItem {
                    text: qsTr("History"); icon.name: "history"
                    current: root.page === "history"
                    onClicked: root.pageRequested("history")
                }
                NavItem {
                    text: qsTr("Statistics"); icon.name: "bar_chart"
                    current: root.page === "stats"
                    onClicked: root.pageRequested("stats")
                }
                NavItem {
                    visible: root.hasSpotify
                    text: qsTr("Spotify"); icon.name: "graphic_eq"
                    current: root.page === "spotify"
                    onClicked: root.pageRequested("spotify")
                }
                NavItem {
                    text: qsTr("Settings"); icon.name: "settings"
                    current: root.page === "settings"
                    onClicked: root.pageRequested("settings")
                }
            }

            Rectangle { width: parent.width; height: 1; color: Theme.outlineVariant }

            Column {
                width: parent.width
                spacing: Theme.xs

                Text {
                    x: Theme.md
                    text: qsTr("EXTENSIONS")
                    font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.4 }
                    color: Theme.outline
                }
                NavItem {
                    compact: true; text: qsTr("Plugins"); icon.name: "extension"
                    current: root.page === "plugins"
                    onClicked: root.pageRequested("plugins")
                }
                NavItem {
                    compact: true; text: qsTr("Mangayomi"); icon.name: "hub"
                    current: root.page === "extensions"
                    onClicked: root.pageRequested("extensions")
                }
                NavItem {
                    compact: true; text: qsTr("Catalog"); icon.name: "travel_explore"
                    current: root.page === "catalog"
                    onClicked: root.pageRequested("catalog")
                }
            }

            Rectangle { width: parent.width; height: 1; color: Theme.outlineVariant }

            Column {
                width: parent.width
                spacing: Theme.xs

                Text {
                    x: Theme.md
                    text: qsTr("TOOLS & PLAYBACK")
                    font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.4 }
                    color: Theme.outline
                }
                NavItem {
                    compact: true; text: qsTr("Open URL"); icon.name: "link"
                    current: root.page === "url"
                    onClicked: root.pageRequested("url")
                }
                NavItem {
                    compact: true
                    text: qsTr("Play Queue"); icon.name: "queue_music"
                    current: root.page === "queue"
                    onClicked: root.pageRequested("queue")
                }
                NavItem {
                    compact: true
                    text: qsTr("Video Stage"); icon.name: "smart_display"
                    enabled: root.hasVideo
                    onClicked: root.pageRequested("video")
                }
            }
        }
    }
}
