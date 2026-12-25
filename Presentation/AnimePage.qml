pragma ComponentBehavior: Bound
import QtQuick

// The series of the video library that are anime, with their covers.
Item {
    id: root

    required property VideoController videos
    required property AnimeController anime
    required property AnimeSyncController animeSync
    required property LibraryController library
    required property RelatedController related

    signal accountRequested()
    /// For a title that is not in the library, with its page at AniList.
    signal searchRequested(string title, string page)

    SeriesPage {
        anchors.fill: parent
        visible: root.videos.opened.isOpen
        pageTitle: qsTr("Anime")
        series: root.videos.opened
        videos: root.videos
        anime: root.anime
        animeSync: root.animeSync
        library: root.library
        related: root.related
        onSearchRequested: (title, page) => root.searchRequested(title, page)
    }
    Item {
        anchors.fill: parent
        visible: !root.videos.opened.isOpen

        PageHeader {
            id: header
            width: parent.width
            title: qsTr("Anime")
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.anime.waiting > 0 && !root.anime.failed && grid.count > 0
                text: root.anime.waiting === 1 ? qsTr("Looking up 1 series...") : qsTr("Looking up %1 series...").arg(root.anime.waiting)
                font { family: Theme.body; pixelSize: 13 }
                color: Theme.textMuted
            }
            ActionButton {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.anime.failed && grid.count > 0
                text: qsTr("AniList could not be reached. Try Again")
                icon.name: "refresh"
                onClicked: root.anime.retry()
            }
            ActionButton {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.anime.online
                text: !root.animeSync.signedIn ? qsTr("Connect AniList") : root.animeSync.problem !== "" ? qsTr("AniList: Problem")
                    : root.animeSync.busy ? qsTr("Syncing...") : root.animeSync.userName !== "" ? root.animeSync.userName : qsTr("AniList")
                icon.name: root.animeSync.signedIn ? "sync" : "login"
                danger: root.animeSync.signedIn && root.animeSync.problem !== ""
                onClicked: root.accountRequested()
            }
            ActionButton {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.animeSync.signedIn
                text: qsTr("Set a Status...")
                icon.name: "search"
                onClicked: listDialog.ask("")
            }
        }
        AnimeListDialog {
            id: listDialog
            anime: root.anime
            animeSync: root.animeSync
            onAccountRequested: root.accountRequested()
        }
        VideoGrid {
            id: grid
            anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom; leftMargin: Theme.lg; rightMargin: Theme.md; topMargin: Theme.sm }
            smallest: 190
            ratio: 10 / 7
            model: root.anime.list
            delegate: VideoCard {
                required property string seriesId
                required property url cover
                required property int seasonCount
                required property int episodeCount
                required property int watchedCount
                width: grid.cardWidth
                height: grid.cardHeight
                ratio: grid.ratio
                placeholder: "auto_awesome"
                artwork: cover
                subtitle: [seasonCount === 1 ? qsTr("1 season") : qsTr("%1 seasons").arg(seasonCount),
                           episodeCount === 1 ? qsTr("1 episode") : qsTr("%1 episodes").arg(episodeCount)].join(" · ")
                badge: watchedCount + " / " + episodeCount
                progress: finished ? 0 : watchedCount / episodeCount
                finished: watchedCount === episodeCount
                onClicked: root.videos.openSeries(seriesId)
            }
        }
        EmptyHint {
            id: hint
            anchors.centerIn: parent
            visible: grid.count === 0
            icon: "auto_awesome"
            title: !root.anime.online ? qsTr("See your anime with covers and descriptions")
                 : root.videos.seriesTotal === 0 ? qsTr("No series yet")
                 : root.anime.failed ? qsTr("AniList could not be reached")
                 : root.anime.waiting > 0 ? qsTr("Looking up your series...") : qsTr("No anime recognized")
            text: !root.anime.online ? qsTr("To find out which of your series are anime, TempestPlayer sends the title of every series in your video library to anilist.co. File names and folders are never sent. No account is needed.")
                : root.videos.seriesTotal === 0 ? qsTr("Series come from your video library. Episodes are recognized by names such as \"Show S01E02.mkv\" or \"[Group] Show - 02.mkv\".")
                : root.anime.failed ? qsTr("Your videos work as always. Check the internet connection, or try again later.")
                : root.anime.waiting > 0 ? (root.anime.waiting === 1 ? qsTr("1 is left.") : qsTr("%1 are left. AniList allows one every two seconds.").arg(root.anime.waiting))
                : qsTr("If one is missing, open it on the Videos page and choose \"Find Anime...\".")
        }
        ActionButton {
            anchors { horizontalCenter: parent.horizontalCenter; top: hint.bottom; topMargin: Theme.md }
            visible: hint.visible && !root.anime.online
            large: true
            highlighted: true
            text: qsTr("Look Up My Series")
            icon.name: "travel_explore"
            onClicked: root.anime.online = true
        }
        ActionButton {
            anchors { horizontalCenter: parent.horizontalCenter; top: hint.bottom; topMargin: Theme.md }
            visible: hint.visible && root.anime.online && root.anime.failed
            large: true
            text: qsTr("Try Again")
            icon.name: "refresh"
            onClicked: root.anime.retry()
        }
    }
}
