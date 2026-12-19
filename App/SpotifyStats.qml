import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Tempest.Ui
import Tempest.Spotify

// Spotify's own top lists, unchanged. Only in the personal build.
Item {
    id: root

    required property SpotifyController spotify
    signal signInRequested()

    onVisibleChanged: if (visible) spotify.loadTops()
    Connections {
        target: root.spotify
        function onSessionChanged() { if (root.visible) root.spotify.loadTops(); }
    }

    Flickable {
        id: scroll
        visible: root.spotify.signedIn
        anchors.fill: parent
        contentHeight: content.height + 2 * Theme.lg
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}

        Column {
            id: content
            x: Theme.lg; y: Theme.lg
            width: scroll.width - 2 * Theme.lg
            spacing: Theme.lg
            TabStrip {
                options: [
                    { value: SpotifyController.Weeks, text: qsTr("4 Weeks") },
                    { value: SpotifyController.Months, text: qsTr("6 Months") },
                    { value: SpotifyController.Years, text: qsTr("1 Year") }
                ]
                current: root.spotify.range
                onSelected: value => root.spotify.range = value
            }
            GridLayout {
                width: parent.width
                columns: width >= 760 ? 2 : 1
                columnSpacing: Theme.lg
                rowSpacing: Theme.lg
                RankedList {
                    Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
                    title: qsTr("Top Songs on Spotify")
                    emptyText: root.spotify.loading ? qsTr("Loading…") : qsTr("Nothing yet")
                    items: root.spotify.topSongs
                    clickable: true
                    onActivated: row => root.spotify.playTop(row)
                }
                RankedList {
                    Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
                    title: qsTr("Top Artists on Spotify")
                    emptyText: root.spotify.loading ? qsTr("Loading…") : qsTr("Nothing yet")
                    placeholder: "artist"
                    items: root.spotify.topArtists
                    clickable: true
                    onActivated: row => root.spotify.openTopArtist(row)
                }
            }
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: root.spotify.problem !== "" ? root.spotify.problem
                    : qsTr("These lists come from Spotify, which does not say how often you played something. They are not added to the numbers of this PC.")
                font { family: Theme.body; pixelSize: 12 }
                color: root.spotify.problem !== "" ? Theme.danger : Theme.textMuted
            }
        }
    }

    Column {
        anchors.centerIn: parent
        visible: !root.spotify.signedIn
        spacing: Theme.lg
        EmptyHint {
            icon: "graphic_eq"
            title: qsTr("Not connected to Spotify")
            text: qsTr("Sign in on the Spotify page to see your top songs and artists.")
        }
        ActionButton {
            anchors.horizontalCenter: parent.horizontalCenter
            large: true
            highlighted: true
            text: qsTr("Go to Spotify")
            onClicked: root.signInRequested()
        }
    }
}
