pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// About one title: what it is, its episodes, and the streams to choose from.
Rectangle {
    id: root
    required property var extensions
    required property var cast
    required property var related
    readonly property var item: extensions.item ?? null
    readonly property bool isSeries: extensions.episodes.length > 1
    property bool showAll: false
    signal backRequested()
    signal searchRequested(string title)

    color: Style.background
    onItemChanged: if (item === null) { showAll = false; list.touched = false; }

    component StreamList: Column {
        width: parent?.width ?? 0
        spacing: 8
        BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; palette.dark: Style.accent; running: root.extensions.streamsLoading; visible: running }
        AppText { width: parent.width; visible: root.extensions.streamsLoading; horizontalAlignment: Text.AlignHCenter; muted: true; text: qsTr("Looking for streams...") }
        AppText { width: parent.width; visible: text !== ""; text: root.extensions.streamsError; color: Style.danger }
        Repeater {
            model: root.extensions.streams
            ListRow {
                required property int index
                required property var modelData
                width: parent.width
                title: modelData.title
                details: modelData.details
                fill: Style.surfaceHigh
                onClicked: { streamSheet.close(); root.extensions.play(index); }
            }
        }
    }

    MouseArea { anchors.fill: parent } // Nothing below reacts.

    ColumnLayout {
        anchors {
            fill: parent
            topMargin: root.SafeArea.margins.top
            bottomMargin: root.SafeArea.margins.bottom
            leftMargin: root.SafeArea.margins.left + Style.gap
            rightMargin: root.SafeArea.margins.right + Style.gap
        }
        PageTitle { Layout.fillWidth: true; text: root.extensions.sourceName; canGoBack: true; onBackRequested: root.backRequested() }
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: root.isSeries ? root.extensions.shownEpisodes : []
            delegate: ListRow {
                required property var modelData
                width: list.width
                title: modelData.title
                details: modelData.details
                chosen: root.extensions.episode === modelData.row
                onClicked: { root.extensions.openEpisode(modelData.row); streamSheet.open(); }
            }
            // The header grows when the description and cover arrive.
            property bool touched: false
            onMovementStarted: touched = true
            onHeaderItemChanged: touched = false
            header: Column {
                onHeightChanged: if (!list.touched) Qt.callLater(list.positionViewAtBeginning)
                width: list.width
                spacing: Style.gap
                bottomPadding: Style.gap
                Row {
                    width: parent.width
                    spacing: Style.gap
                    Image {
                        id: cover
                        width: status === Image.Ready ? 110 : 0
                        height: 165
                        source: root.item?.cover ?? ""
                        sourceSize: Qt.size(330, 495)
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                    }
                    Column {
                        width: parent.width - cover.width - Style.gap
                        spacing: 6
                        AppText { width: parent.width; text: root.item?.title ?? ""; maximumLineCount: 4; elide: Text.ElideRight; font { family: Style.headline; pixelSize: 21 } }
                        AppText {
                            width: parent.width
                            muted: true
                            text: [root.item?.status ?? "", (root.item?.genres ?? []).join(", ")].filter(part => part !== "").join(" · ")
                            maximumLineCount: 3
                            elide: Text.ElideRight
                        }
                        Flow {
                            width: parent.width
                            spacing: 8
                            BigButton {
                                visible: root.extensions.favoritesOn
                                text: root.extensions.favorite ? qsTr("In Favorites") : qsTr("Favorite")
                                symbol: root.extensions.favorite ? "check" : "favorite"
                                onClicked: root.extensions.toggleFavorite()
                            }
                            BigButton { symbol: "groups"; text: qsTr("Cast"); onClicked: castSheet.open() }
                            BigButton { visible: root.item?.mayBeAnime ?? false; symbol: "account_tree"; text: qsTr("Related"); onClicked: relatedSheet.open() }
                        }
                    }
                }
                AppText {
                    width: parent.width
                    visible: text !== ""
                    muted: true
                    text: root.item?.error || (root.item?.description ?? "")
                    maximumLineCount: root.showAll ? 1000 : 4
                    elide: Text.ElideRight
                    TapHandler { onTapped: root.showAll = !root.showAll }
                }
                RowLayout {
                    visible: root.isSeries
                    width: parent.width
                    AppText { Layout.fillWidth: true; text: qsTr("Episodes"); font { family: Style.headline; pixelSize: 19 } }
                    BigButton {
                        symbol: "swap_vert"
                        text: root.extensions.newestFirst ? qsTr("Newest first") : qsTr("Oldest first")
                        onClicked: root.extensions.newestFirst = !root.extensions.newestFirst
                    }
                }
                ListView {
                    visible: count > 0
                    width: parent.width
                    height: 40
                    orientation: ListView.Horizontal
                    spacing: 8
                    model: root.extensions.seasons
                    currentIndex: root.extensions.seasons.findIndex(season => season.value === root.extensions.season)
                    delegate: Chip {
                        required property var modelData
                        text: modelData.text
                        chosen: root.extensions.season === modelData.value
                        onClicked: root.extensions.season = modelData.value
                    }
                }
                AppText { visible: root.extensions.episodes.length === 1; text: qsTr("Streams"); font { family: Style.headline; pixelSize: 19 } }
                StreamList { visible: root.extensions.episodes.length === 1 }
                AppText { visible: root.extensions.episodes.length === 0 && root.item?.loading === false && !root.item?.error; muted: true; text: qsTr("No episodes found.") }
            }
        }
    }
    BusyIndicator { anchors.centerIn: parent; palette.dark: Style.accent; running: root.item?.loading === true; visible: running }

    Sheet {
        id: streamSheet
        title: root.extensions.episodes[root.extensions.episode]?.title ?? ""
        StreamList {}
    }
    CastSheet { id: castSheet; cast: root.cast }
    RelatedSheet { id: relatedSheet; related: root.related; onSearchRequested: title => root.searchRequested(title) }
    Connections {
        target: root.extensions
        // Going on with a series chooses the episode by itself.
        function onStreamsChanged() {
            if (root.visible && root.isSeries && root.extensions.episode >= 0 && root.extensions.streamsLoading)
                streamSheet.open();
        }
        function onPlayRequested() { streamSheet.close(); }
    }
}
