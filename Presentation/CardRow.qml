import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// A list entry that can be moved by dragging its handle or with arrow buttons.
T.AbstractButton {
    id: root
    focusPolicy: Qt.TabFocus

    required property string title
    property string details
    property var artists: [] ///< Names in the details that lead to their page.
    property string trailing
    property string iconName
    property url artwork
    property bool current: false
    property real zoom: 1
    readonly property int coverSize: Math.max(24, Math.round(40 * zoom))
    property bool reorderable: true
    property bool removable: true
    property string removeIcon: "close"
    property string removeLabel: qsTr("Remove")
    /// Extra buttons before the arrows.
    default property alias actions: extra.data

    /// Supplied by the list.
    required property int position
    required property int total
    property int gap: Theme.sm
    signal moveRequested(int to)
    signal removeRequested()

    implicitHeight: Math.max(44, coverSize + 24)
    leftPadding: Theme.md
    rightPadding: Theme.md
    z: handle.drag.active ? 1 : 0
    Accessible.name: title + ", " + details
    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Rectangle {
        radius: Theme.radiusLarge
        color: handle.drag.active ? Theme.surfaceHigh : Theme.surface
        border.width: Theme.borderWidth
        border.color: root.current || root.hovered || root.visualFocus ? Theme.accent : Theme.outlineVariant
        Behavior on border.color { ColorAnimation { duration: Theme.stateChange } }
    }
    contentItem: RowLayout {
        spacing: Theme.md
        Icon {
            visible: root.reorderable
            Layout.preferredWidth: 20
            name: "drag_indicator"
            color: root.current ? Theme.accent : Theme.textMuted
            MouseArea {
                id: handle
                property real startY: 0
                anchors { fill: parent; margins: -10 }
                cursorShape: drag.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                preventStealing: true
                drag { target: root; axis: Drag.YAxis; threshold: 2 }
                onPressed: startY = root.y
                onReleased: {
                    const step = Math.round((root.y - startY) / (root.height + root.gap));
                    const to = Math.max(0, Math.min(root.total - 1, root.position + step));
                    root.y = startY;
                    if (to !== root.position)
                        root.moveRequested(to);
                }
                onCanceled: root.y = startY
            }
        }
        CoverArt {
            visible: root.iconName !== ""
            implicitWidth: root.coverSize; implicitHeight: root.coverSize
            color: Theme.surfaceHigh
            border.width: 0
            source: root.artwork
            placeholder: root.iconName
        }
        Column {
            Layout.fillWidth: true
            spacing: 2
            Text {
                width: parent.width
                text: root.title
                elide: Text.ElideRight
                font { family: Theme.headline; pixelSize: Math.round(Math.max(13, Math.min(20, 9 + 6 * root.zoom))); variableAxes: ({ "wght": 600 }) }
                color: Theme.text
            }
            ArtistText {
                width: parent.width
                visible: plain !== ""
                plain: root.details
                artists: root.artists
                font { family: Theme.mono; pixelSize: 11 }
                color: root.current ? Theme.accent : Theme.textMuted
            }
        }
        Text {
            visible: text !== ""
            text: root.trailing
            font { family: Theme.mono; pixelSize: 11 }
            color: root.current ? Theme.accent : Theme.textMuted
        }
        Row {
            spacing: Theme.xs
            Row { id: extra; spacing: Theme.xs }
            SquareButton {
                visible: root.reorderable
                enabled: root.position > 0
                label: qsTr("Move up")
                icon.name: "arrow_upward"
                onClicked: root.moveRequested(root.position - 1)
            }
            SquareButton {
                visible: root.reorderable
                enabled: root.position < root.total - 1
                label: qsTr("Move down")
                icon.name: "arrow_downward"
                onClicked: root.moveRequested(root.position + 1)
            }
            SquareButton {
                visible: root.removable
                danger: true
                label: root.removeLabel
                icon.name: root.removeIcon
                onClicked: root.removeRequested()
            }
        }
    }
}
