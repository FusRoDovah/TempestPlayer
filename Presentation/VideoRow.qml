import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// A video in the library. A click plays it or continues where it was left.
T.AbstractButton {
    id: root
    focusPolicy: Qt.TabFocus

    required property string videoId
    required property string title
    required property url source
    required property string details
    required property string artworkKey
    required property real durationMs
    required property real positionMs
    required property bool watched
    property url artwork
    property string label: title ///< What the row shows as the title.
    readonly property bool started: positionMs > 0
    signal menuRequested(point position)

    implicitHeight: started ? 92 : 78
    padding: Theme.sm
    leftPadding: Theme.md
    rightPadding: Theme.md
    Accessible.name: label + ", " + state.text
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: point => root.menuRequested(root.mapToItem(null, point.position))
    }

    background: Rectangle {
        radius: Theme.radius
        color: "#151D1E"
        border.width: Theme.borderWidth
        border.color: root.hovered || root.visualFocus || root.started ? Theme.accent
                    : root.watched ? Qt.alpha(Theme.success, 0.4) : Theme.outlineVariant
    }
    contentItem: ColumnLayout {
        spacing: Theme.sm
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.md
            Icon {
                name: root.started ? "play_circle" : root.watched ? "check_circle" : "radio_button_unchecked"
                size: 22
                color: root.started ? Theme.accent : root.watched ? Theme.success : Theme.textMuted
            }
            CoverArt {
                implicitWidth: 104; implicitHeight: 58
                source: root.artwork
                placeholder: "movie"
            }
            Column {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    width: parent.width
                    text: root.label
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font { family: Theme.headline; pixelSize: 15; variableAxes: ({ "wght": 600 }) }
                    color: Theme.text
                }
                Text {
                    id: state
                    width: parent.width
                    text: [root.started ? qsTr("Resume at %1 / %2").arg(Theme.formatTime(root.positionMs)).arg(Theme.formatTime(root.durationMs))
                                        : (root.watched ? qsTr("Watched") : qsTr("Unwatched")) + " · " + Theme.formatTime(root.durationMs),
                           root.details].filter(part => part !== "").join(" · ")
                    elide: Text.ElideRight
                    font { family: Theme.mono; pixelSize: 11 }
                    color: root.started ? Theme.accent : root.watched ? Theme.success : Theme.textMuted
                }
            }
            ActionButton {
                primary: root.started
                text: root.started ? qsTr("Resume") : root.watched ? qsTr("Replay") : qsTr("Play")
                onClicked: root.clicked()
            }
            IconButton {
                id: more
                label: qsTr("More")
                icon.name: "more_vert"
                onClicked: root.menuRequested(more.mapToItem(null, 0, more.height))
            }
        }
        ProgressLine {
            visible: root.started
            Layout.fillWidth: true
            value: root.positionMs / Math.max(1, root.durationMs)
        }
    }
}
