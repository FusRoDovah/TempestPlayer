pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: root

    required property HistoryController history
    required property ConfirmDialog confirmDialog

    function when(date: date): string {
        const day = new Date(date).setHours(0, 0, 0, 0);
        const today = new Date().setHours(0, 0, 0, 0);
        const days = Math.round((today - day) / 86400000);
        const time = date.toLocaleTimeString(Qt.locale(), Locale.ShortFormat);
        if (days === 0)
            return qsTr("Today, %1").arg(time);
        if (days === 1)
            return qsTr("Yesterday, %1").arg(time);
        return date.toLocaleDateString(Qt.locale(), Locale.ShortFormat) + ", " + time;
    }

    PageHeader {
        id: header
        width: parent.width
        title: qsTr("Playback History")
        ActionButton {
            large: true
            danger: true
            visible: list.count > 0
            text: qsTr("Clear")
            icon.name: "delete_sweep"
            onClicked: root.confirmDialog.ask(qsTr("Clear the whole history?"), qsTr("This cannot be undone."),
                                              qsTr("Clear"), () => root.history.clear())
        }
        TabStrip {
            anchors.verticalCenter: parent.verticalCenter
            options: [
                { value: HistoryController.All, text: qsTr("All") },
                { value: HistoryController.Music, text: qsTr("Music") },
                { value: HistoryController.Videos, text: qsTr("Videos") }
            ]
            current: root.history.filter
            onSelected: value => root.history.filter = value
        }
    }
    CardList {
        id: list
        anchors { left: parent.left; top: header.bottom; bottom: parent.bottom; margins: Theme.lg }
        width: Math.min(896, parent.width - 2 * Theme.lg)
        model: root.history.items
        delegate: CardRow {
            required property int index
            required property string subtitle
            required artists
            required property bool isVideo
            required property date startedAt
            required property real endPosition
            required property real durationMs
            required property real progress
            required property bool playable

            width: list.width - Theme.md
            enabled: playable
            opacity: playable ? 1 : 0.6
            iconName: isVideo ? "movie" : "music_note"
            details: [subtitle !== "" ? subtitle : isVideo ? qsTr("Video") : qsTr("Music")].concat(
                progress < 1 && durationMs > 0
                    ? [qsTr("Stopped at %1 / %2").arg(Theme.formatTime(endPosition)).arg(Theme.formatTime(durationMs))] : [],
                [root.when(startedAt)]).join(" · ")
            trailing: Math.round(progress * 100) + "%"
            current: false
            reorderable: false
            position: index
            total: list.count
            removeLabel: qsTr("Remove from history")
            onClicked: root.history.play(index)
            onRemoveRequested: root.history.remove(index)
        }
    }
    EmptyHint {
        anchors.centerIn: parent
        visible: list.count === 0
        icon: "history"
        title: qsTr("Nothing played yet")
        text: qsTr("Music and videos you play are listed here. The list stays on this computer.")
    }
}
