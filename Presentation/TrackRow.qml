import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// One track. A click plays it.
T.AbstractButton {
    id: root
    focusPolicy: Qt.TabFocus

    required property int index
    required property string trackId
    required property string title
    required property string artist
    required property string album
    required property string quality
    required property int trackNumber
    required property real durationMs

    /// Shows artist, album and format in their own columns.
    property bool wide: false
    property bool current: false
    signal menuRequested(point position)

    implicitHeight: 40
    leftPadding: Theme.sm
    rightPadding: Theme.sm
    Accessible.name: title + ", " + artist
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: point => root.menuRequested(root.mapToItem(null, point.position))
    }

    background: Rectangle {
        radius: Theme.radius
        color: root.hovered ? Theme.surfaceHigh : "transparent"
        border.width: root.visualFocus ? 1 : 0
        border.color: Theme.accent
        Rectangle {
            visible: root.index > 0 && !root.hovered
            width: parent.width; height: 1
            color: Theme.outlineVariant
            opacity: 0.6
        }
    }
    contentItem: RowLayout {
        spacing: Theme.md
        Item {
            implicitWidth: 24
            Layout.fillHeight: true
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: !root.hovered && !root.current
                text: String(root.wide || root.trackNumber === 0 ? root.index + 1 : root.trackNumber).padStart(2, "0")
                font { family: Theme.mono; pixelSize: 12 }
                color: Theme.textMuted
            }
            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.hovered || root.current
                name: root.hovered ? "play_arrow" : "graphic_eq"
                color: Theme.accent
            }
        }
        Text {
            Layout.fillWidth: true
            Layout.preferredWidth: 3
            text: root.title
            elide: Text.ElideRight
            font { family: Theme.body; pixelSize: 14 }
            color: root.current ? Theme.accent : Theme.text
        }
        Text {
            visible: root.wide
            Layout.fillWidth: true
            Layout.preferredWidth: 2
            text: root.artist
            elide: Text.ElideRight
            font { family: Theme.body; pixelSize: 13 }
            color: Theme.textMuted
        }
        Text {
            visible: root.wide
            Layout.fillWidth: true
            Layout.preferredWidth: 2
            text: root.album
            elide: Text.ElideRight
            font { family: Theme.body; pixelSize: 13 }
            color: Theme.textMuted
        }
        Text {
            visible: root.wide && root.width > 800
            Layout.preferredWidth: 150
            text: root.quality
            elide: Text.ElideRight
            font { family: Theme.mono; pixelSize: 11 }
            color: Theme.textMuted
        }
        Item {
            implicitWidth: Math.max(28, time.implicitWidth)
            implicitHeight: 28
            Text {
                id: time
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                visible: !root.hovered
                text: Theme.formatTime(root.durationMs)
                font { family: Theme.mono; pixelSize: 12 }
                color: Theme.textMuted
            }
            IconButton {
                id: more
                anchors.right: parent.right
                visible: root.hovered
                label: qsTr("More")
                icon.name: "more_vert"
                onClicked: root.menuRequested(more.mapToItem(null, 0, more.height))
            }
        }
    }
}
