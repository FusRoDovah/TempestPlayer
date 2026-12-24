pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// What was played on this computer. Spotify adds a second view
// with its own lists; the two are never added up.
Item {
    id: root

    required property StatsController stats
    required property LibraryController library
    property bool hasSpotify: false
    property bool showsSpotify: false
    property bool showsTable: false
    readonly property Item spotifyHost: spotifyArea

    readonly property real playedMs: stats.musicMs + stats.videoMs + stats.youTubeMs
    // Checked to be distinguishable on the panels, also when color-blind.
    readonly property var series: [
        { key: "music", name: qsTr("Music"), color: "#00A9BD", ms: stats.musicMs },
        { key: "video", name: qsTr("Videos"), color: "#D9822B", ms: stats.videoMs },
        { key: "youTube", name: qsTr("YouTube"), color: "#9B7BEA", ms: stats.youTubeMs }
    ]

    function listed(items: var, byTime: bool): var {
        return items.map(item => ({
            title: item.title, subtitle: item.subtitle, artists: item.trackId && item.subtitle ? [item.subtitle] : [], artwork: library.artworkUrl(item.artworkKey),
            value: byTime ? Theme.formatDuration(item.playedMs) : item.plays === 1 ? qsTr("1 play") : qsTr("%1 plays").arg(item.plays)
        }));
    }

    Binding { target: root.stats; property: "active"; value: root.visible && !root.showsSpotify }

    PageHeader {
        id: header
        width: parent.width
        title: qsTr("Statistics")
        TabStrip {
            visible: root.hasSpotify
            options: [{ value: false, text: qsTr("This PC") }, { value: true, text: qsTr("Spotify") }]
            current: root.showsSpotify
            onSelected: value => root.showsSpotify = value
        }
        TabStrip {
            visible: !root.showsSpotify
            options: [
                { value: StatsController.Week, text: qsTr("Week") },
                { value: StatsController.Month, text: qsTr("Month") },
                { value: StatsController.Year, text: qsTr("Year") },
                { value: StatsController.AllTime, text: qsTr("All Time") }
            ]
            current: root.stats.range
            onSelected: value => root.stats.range = value
        }
    }

    Item {
        id: spotifyArea
        visible: root.showsSpotify
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
    }

    Flickable {
        id: scroll
        visible: !root.showsSpotify && root.playedMs > 0
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        contentHeight: content.height + 2 * Theme.lg
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}

        Column {
            id: content
            x: Theme.lg; y: Theme.lg
            width: scroll.width - 2 * Theme.lg
            spacing: Theme.lg

            // The sums; their colored squares are also the legend of the chart.
            RowLayout {
                width: parent.width
                spacing: Theme.md
                Repeater {
                    model: [{ name: qsTr("Total"), ms: root.playedMs }].concat(root.series)
                    Rectangle {
                        id: tile
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        implicitHeight: 84
                        radius: Theme.radiusLarge
                        color: Theme.surface
                        border.width: Theme.borderWidth
                        border.color: Theme.outlineVariant
                        Column {
                            anchors { left: parent.left; right: parent.right; margins: Theme.md; verticalCenter: parent.verticalCenter }
                            spacing: Theme.xs
                            Row {
                                spacing: Theme.sm
                                Rectangle {
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: tile.modelData.color !== undefined
                                    width: 10; height: 10; radius: 2
                                    color: tile.modelData.color ?? "transparent"
                                }
                                Text {
                                    text: tile.modelData.name
                                    font { family: Theme.body; pixelSize: 13 }
                                    color: Theme.textMuted
                                }
                            }
                            Text {
                                width: parent.width
                                text: Theme.formatDuration(tile.modelData.ms)
                                fontSizeMode: Text.HorizontalFit
                                minimumPixelSize: 12
                                font { family: Theme.headline; pixelSize: 22; variableAxes: ({ "wght": 600 }) }
                                color: Theme.text
                            }
                        }
                    }
                }
            }

            Rectangle {
                width: parent.width
                height: 64 + (root.showsTable ? table.height + Theme.md : 260)
                radius: Theme.radiusLarge
                color: Theme.surface
                border.width: Theme.borderWidth
                border.color: Theme.outlineVariant
                Text {
                    x: Theme.md; y: Theme.md
                    text: qsTr("Time played")
                    font { family: Theme.headline; pixelSize: 16; variableAxes: ({ "wght": 600 }) }
                    color: Theme.text
                }
                IconButton {
                    anchors { right: parent.right; top: parent.top; margins: Theme.sm }
                    label: root.showsTable ? qsTr("Show as chart") : qsTr("Show as table")
                    icon.name: root.showsTable ? "bar_chart" : "table_rows"
                    onClicked: root.showsTable = !root.showsTable
                }
                StatsChart {
                    visible: !root.showsTable
                    anchors { fill: parent; margins: Theme.md; topMargin: 48 }
                    bars: root.stats.bars
                    series: root.series
                }
                Column {
                    id: table
                    visible: root.showsTable
                    x: Theme.md; y: 52
                    width: parent.width - 2 * Theme.md
                    Repeater {
                        // Days without anything would only make it long.
                        model: !root.showsTable ? [] : [null].concat(root.stats.bars.filter(bar => bar.music + bar.video + bar.youTube > 0).reverse())
                        Row {
                            id: line
                            required property var modelData
                            width: table.width
                            height: 26
                            Text {
                                width: parent.width * 0.4
                                elide: Text.ElideRight
                                text: line.modelData ? line.modelData.name : ""
                                font { family: Theme.body; pixelSize: 13 }
                                color: Theme.text
                            }
                            Repeater {
                                model: root.series
                                Text {
                                    required property var modelData
                                    width: line.width * 0.2
                                    horizontalAlignment: Text.AlignRight
                                    text: line.modelData ? Theme.formatDuration(line.modelData[modelData.key]) : modelData.name
                                    font { family: Theme.mono; pixelSize: 12 }
                                    color: line.modelData ? Theme.text : Theme.textMuted
                                }
                            }
                        }
                    }
                }
            }

            GridLayout {
                width: parent.width
                columns: width >= 760 ? 2 : 1
                columnSpacing: Theme.lg
                rowSpacing: Theme.lg
                RankedList {
                    Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
                    title: qsTr("Top Songs")
                    items: root.listed(root.stats.tracks, false)
                    clickable: true
                    onActivated: row => root.stats.playTrack(row)
                }
                RankedList {
                    Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
                    title: qsTr("Top Artists")
                    placeholder: "artist"
                    items: root.listed(root.stats.artists, false)
                    clickable: true
                    onActivated: row => Links.artistRequested(root.stats.artists[row].title)
                }
                RankedList {
                    Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
                    title: qsTr("Top Albums")
                    placeholder: "album"
                    items: root.listed(root.stats.albums, false)
                }
                RankedList {
                    Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
                    title: qsTr("Most Watched Videos")
                    placeholder: "movie"
                    items: root.listed(root.stats.videos, true)
                }
            }
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: qsTr("Counted from your playback history on this computer; clearing the history clears this too. The lists count a play after 30 seconds, or at the end.")
                font { family: Theme.body; pixelSize: 12 }
                color: Theme.textMuted
            }
        }
    }

    EmptyHint {
        anchors.centerIn: parent
        visible: !root.showsSpotify && root.playedMs === 0
        icon: "bar_chart"
        title: qsTr("Nothing played in this time")
        text: qsTr("Play music or videos, and this page shows what you play most. The numbers stay on this computer.")
    }
}
