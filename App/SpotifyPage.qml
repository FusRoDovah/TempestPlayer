pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Tempest.Ui
import Tempest.Spotify

// The user's Spotify library, played by remote control of a Spotify app.
Item {
    id: root

    required property SpotifyController spotify
    required property PlaybackController player

    readonly property bool ranked: spotify.section === SpotifyController.TopTracks
                                   || spotify.section === SpotifyController.TopArtists

    PageHeader {
        id: header
        width: parent.width
        icon: "graphic_eq"
        title: root.spotify.heading !== "" ? root.spotify.heading : qsTr("Spotify")
        details: root.spotify.signedIn && root.spotify.userName !== "" ? qsTr("Signed in as %1").arg(root.spotify.userName) : ""
        canGoBack: root.spotify.heading !== ""
        onBackRequested: root.spotify.back()

        ActionButton {
            visible: root.spotify.headingLink !== ""
            text: qsTr("Open in Spotify")
            icon.name: "open_in_new"
            onClicked: root.spotify.openHeadingInSpotify()
        }
        IconButton {
            visible: root.spotify.signedIn
            label: qsTr("Reload")
            icon.name: "refresh"
            onClicked: root.spotify.reload()
        }
        ActionButton {
            visible: root.spotify.signedIn
            text: qsTr("Disconnect")
            icon.name: "logout"
            onClicked: root.spotify.signOut()
        }
    }

    // Setting up: the user's own Spotify app, then signing in.
    Flickable {
        visible: !root.spotify.signedIn
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        contentHeight: setup.height + 2 * Theme.lg
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Rectangle {
            id: setup
            x: Theme.lg; y: Theme.lg
            width: Math.min(root.width - 2 * Theme.lg, 760)
            height: steps.height + 2 * Theme.lg
            radius: Theme.radiusLarge
            color: Theme.surface
            border.width: Theme.borderWidth
            border.color: Theme.outlineVariant

            Column {
                id: steps
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.lg }
                spacing: Theme.md

                Text {
                    text: qsTr("Connect your Spotify account")
                    font { family: Theme.headline; pixelSize: 20; variableAxes: ({ "wght": 600 }) }
                    color: Theme.text
                }
                Text {
                    width: parent.width
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    text: qsTr("1. Create an app at developer.spotify.com/dashboard.\n"
                               + "2. Add this Redirect URI to it: http://127.0.0.1:43821/callback\n"
                               + "3. Enter the app's Client ID below. Never enter the Client Secret.\n"
                               + "4. Sign in. Playing needs Spotify Premium and an open Spotify app.")
                    font { family: Theme.body; pixelSize: 14 }
                    lineHeight: 1.3
                    color: Theme.textMuted
                }
                RowLayout {
                    width: parent.width
                    spacing: Theme.sm
                    SearchField {
                        id: clientId
                        Layout.fillWidth: true
                        implicitHeight: 40
                        iconName: "key"
                        font { family: Theme.mono; pixelSize: 13 }
                        placeholderText: qsTr("Client ID")
                        Accessible.name: qsTr("Client ID")
                        text: root.spotify.clientId
                        onAccepted: signIn.clicked()
                    }
                    ActionButton {
                        id: signIn
                        large: true
                        highlighted: true
                        enabled: clientId.text.trim() !== "" && !root.spotify.signingIn
                        text: qsTr("Log in with Spotify")
                        icon.name: "login"
                        onClicked: {
                            root.spotify.clientId = clientId.text;
                            root.spotify.signIn();
                        }
                    }
                }
                RowLayout {
                    visible: root.spotify.signingIn
                    spacing: Theme.md
                    Text {
                        text: qsTr("Waiting for you to approve in the browser...")
                        font { family: Theme.mono; pixelSize: 12 }
                        color: Theme.accent
                    }
                    ActionButton {
                        text: qsTr("Cancel")
                        onClicked: root.spotify.cancelSignIn()
                    }
                }
                Text {
                    visible: text !== ""
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: root.spotify.problem
                    font { family: Theme.body; pixelSize: 13 }
                    color: Theme.danger
                }
                Text {
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: qsTr("The Client ID and the sign-in are kept in Windows Credential Manager. Spotify's sound comes from the Spotify app; TempestPlayer only controls it.")
                    font { family: Theme.body; pixelSize: 12 }
                    color: Theme.textMuted
                }
            }
        }
    }

    // Signed in.
    RowLayout {
        id: toolbar
        visible: root.spotify.signedIn
        anchors { left: parent.left; right: parent.right; top: header.bottom; margins: Theme.lg; topMargin: Theme.md }
        spacing: Theme.md

        TabStrip {
            visible: root.spotify.heading === ""
            options: [
                { value: SpotifyController.Liked, text: qsTr("Liked Songs") },
                { value: SpotifyController.Albums, text: qsTr("Albums") },
                { value: SpotifyController.Playlists, text: qsTr("Playlists") },
                { value: SpotifyController.Artists, text: qsTr("Artists") },
                { value: SpotifyController.Recent, text: qsTr("Recent") },
                { value: SpotifyController.TopTracks, text: qsTr("Top Songs") },
                { value: SpotifyController.TopArtists, text: qsTr("Top Artists") }
            ]
            current: root.spotify.section
            onSelected: value => root.spotify.section = value
        }
        Item { Layout.fillWidth: true }
        OptionBox {
            visible: root.ranked && root.spotify.heading === ""
            implicitWidth: 170
            options: [
                { value: SpotifyController.Weeks, text: qsTr("Last 4 weeks") },
                { value: SpotifyController.Months, text: qsTr("Last 6 months") },
                { value: SpotifyController.Years, text: qsTr("Last year") }
            ]
            current: root.spotify.range
            onSelected: value => root.spotify.range = value
        }
        OptionBox {
            implicitWidth: 220
            Accessible.name: qsTr("Play on")
            options: [{ value: "", text: qsTr("Active Spotify app") }].concat(
                         root.spotify.devices.map(device => ({ value: device.id, text: device.name })))
            current: root.spotify.deviceId
            onSelected: value => root.spotify.deviceId = value
            onPressedChanged: if (pressed) root.spotify.refreshDevices()
        }
    }

    Text {
        id: problem
        visible: root.spotify.signedIn && text !== ""
        anchors { left: parent.left; right: parent.right; top: toolbar.bottom; margins: Theme.lg; topMargin: Theme.sm }
        wrapMode: Text.Wrap
        text: root.spotify.problem
        font { family: Theme.body; pixelSize: 13 }
        color: Theme.danger
    }

    ListView {
        id: list
        visible: root.spotify.signedIn
        anchors {
            left: parent.left; right: parent.right; bottom: attribution.top
            top: problem.visible ? problem.bottom : toolbar.bottom
            leftMargin: Theme.lg; rightMargin: Theme.md; topMargin: Theme.sm
        }
        clip: true
        spacing: Theme.xs
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}
        model: root.spotify.items

        delegate: T.AbstractButton {
            id: row
            required property int index
            required property int kind
            required property string title
            required property string subtitle
            required property url artwork
            required property real durationMs
            required property string uri
            required property string when
            readonly property bool isTrack: kind === 0
            readonly property bool isCurrent: isTrack && root.player.hasMedia && root.player.source.toString() === uri

            width: list.width - Theme.md
            implicitHeight: 60
            padding: Theme.sm
            leftPadding: Theme.md
            rightPadding: Theme.sm
            focusPolicy: Qt.TabFocus
            Accessible.name: title + ", " + subtitle
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            onClicked: root.spotify.activate(index)

            background: Rectangle {
                radius: Theme.radius
                color: row.hovered ? "#151D1E" : "transparent"
                border.width: Theme.borderWidth
                border.color: row.isCurrent || row.visualFocus ? Theme.accent : "transparent"
            }
            contentItem: RowLayout {
                spacing: Theme.md
                Text {
                    Layout.preferredWidth: 28
                    horizontalAlignment: Text.AlignRight
                    text: row.index + 1
                    font { family: Theme.mono; pixelSize: 11 }
                    color: row.isCurrent ? Theme.accent : Theme.textMuted
                }
                CoverArt {
                    implicitWidth: 44; implicitHeight: 44
                    source: row.artwork
                    placeholder: row.kind === 3 ? "person" : row.kind === 2 ? "queue_music" : "album"
                }
                Column {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        width: parent.width
                        text: row.title
                        elide: Text.ElideRight
                        font { family: Theme.body; pixelSize: 14; weight: Font.Medium }
                        color: row.isCurrent ? Theme.accent : Theme.text
                    }
                    Text {
                        width: parent.width
                        text: row.subtitle
                        elide: Text.ElideRight
                        font { family: Theme.body; pixelSize: 12 }
                        color: Theme.textMuted
                    }
                }
                Text {
                    visible: text !== ""
                    text: row.when !== "" ? row.when : row.isTrack && row.durationMs > 0 ? Theme.formatTime(row.durationMs) : ""
                    font { family: Theme.mono; pixelSize: 11 }
                    color: Theme.textMuted
                }
                Icon {
                    visible: !row.isTrack
                    name: "chevron_right"
                    size: 20
                    color: Theme.textMuted
                }
                IconButton {
                    label: qsTr("Open in Spotify")
                    icon.name: "open_in_new"
                    onClicked: root.spotify.openInSpotify(row.index)
                }
            }
        }
    }

    EmptyHint {
        anchors.centerIn: list
        visible: root.spotify.signedIn && list.count === 0
        icon: "graphic_eq"
        title: root.spotify.loading ? qsTr("Loading from Spotify...") : qsTr("Nothing here")
        text: root.spotify.loading ? "" : qsTr("Spotify returned no items for this list.")
    }

    Text {
        id: attribution
        visible: root.spotify.signedIn
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.lg; topMargin: Theme.sm }
        height: visible ? implicitHeight : 0
        text: qsTr("Songs, covers and lists from Spotify. Played in your Spotify app.")
        font { family: Theme.mono; pixelSize: 11 }
        color: Theme.textMuted
    }
}
