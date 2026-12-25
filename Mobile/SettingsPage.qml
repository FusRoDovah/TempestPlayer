import QtQuick

Flickable {
    id: root
    required property var videos
    required property var animeSync
    required property var extensions
    signal subtitlesRequested()
    contentHeight: column.height + Style.gap
    clip: true

    Column {
        id: column
        width: parent.width
        spacing: Style.gap
        PageTitle { width: parent.width; text: qsTr("Settings") }

        AppText { text: "AniList"; font { family: Style.headline; pixelSize: 19 } }
        AppText {
            width: parent.width
            muted: true
            text: !root.animeSync.signedIn ? qsTr("Episodes you watch to the end are added to your AniList.")
                : root.animeSync.userName !== "" ? qsTr("Connected as %1. Episodes you watch to the end are added to your list.").arg(root.animeSync.userName)
                : qsTr("Connected. Episodes you watch to the end are added to your list.")
        }
        AppText { width: parent.width; visible: text !== ""; text: root.animeSync.problem; color: Style.danger }
        BigButton {
            visible: !root.animeSync.signedIn
            width: parent.width
            primary: true
            symbol: "login"
            text: root.animeSync.signingIn ? qsTr("Open the browser again") : qsTr("Log in with AniList")
            onClicked: root.animeSync.signIn()
        }
        BigButton { visible: root.animeSync.signingIn; width: parent.width; text: qsTr("Cancel"); onClicked: root.animeSync.cancelSignIn() }
        AppText { visible: root.animeSync.signingIn; width: parent.width; muted: true; text: qsTr("Sign in there, then come back here.") }
        BigButton { visible: root.animeSync.signedIn; width: parent.width; enabled: !root.animeSync.busy; symbol: "sync"; text: root.animeSync.busy ? qsTr("Syncing...") : qsTr("Sync Now"); onClicked: root.animeSync.syncNow() }
        BigButton { visible: root.animeSync.signedIn; width: parent.width; symbol: "logout"; text: qsTr("Disconnect"); onClicked: root.animeSync.signOut() }

        AppText { topPadding: 8; text: qsTr("Watching"); font { family: Style.headline; pixelSize: 19 } }
        Toggle { width: parent.width; text: qsTr("Play the next episode"); details: qsTr("After a short countdown, when one ends."); checked: root.videos.autoNext; onToggled: root.videos.autoNext = checked }
        BigButton { width: parent.width; symbol: "subtitles"; text: qsTr("How subtitles look"); onClicked: root.subtitlesRequested() }
        Toggle { width: parent.width; text: qsTr("Continue Watching"); checked: root.extensions.continueWatchingOn; onToggled: root.extensions.continueWatchingOn = checked }
        Toggle { width: parent.width; text: qsTr("Favorites"); checked: root.extensions.favoritesOn; onToggled: root.extensions.favoritesOn = checked }

        AppText { topPadding: 8; muted: true; text: "TempestPlayer %1".arg(Qt.application.version) }
        BigButton { width: parent.width; symbol: "license"; text: qsTr("Licenses"); onClicked: Qt.openUrlExternally("https://github.com/FusRoDovah/TempestPlayer/blob/main/THIRD_PARTY_LICENSES.md") }
    }
}
