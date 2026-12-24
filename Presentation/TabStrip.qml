pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

// Connected buttons of which one is selected.
Rectangle {
    id: root

    /// Objects with a value and a text.
    required property var options
    required property var current
    signal selected(var value)

    implicitWidth: row.width + 2 * Theme.borderWidth
    implicitHeight: 30
    radius: Theme.radius
    color: Theme.surfaceLowest
    border.width: Theme.borderWidth
    border.color: Theme.outlineVariant

    Row {
        id: row
        x: Theme.borderWidth; y: Theme.borderWidth
        height: parent.height - 2 * Theme.borderWidth
        Repeater {
            model: root.options
            T.AbstractButton {
                id: tab
                focusPolicy: Qt.TabFocus
                required property int index
                required property var modelData
                readonly property bool isCurrent: modelData.value === root.current
                implicitWidth: label.implicitWidth + 2 * Theme.md
                height: row.height
                checkable: false
                Accessible.name: modelData.text
                Accessible.role: Accessible.PageTab
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                onClicked: root.selected(modelData.value)
                background: Rectangle {
                    radius: Math.max(0, Theme.radius - Theme.borderWidth)
                    color: tab.isCurrent ? Theme.selected : tab.hovered ? Theme.surface : "transparent"
                    border.width: tab.visualFocus ? 1 : 0
                    border.color: Theme.accent
                }
                contentItem: Text {
                    id: label
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    text: tab.modelData.text
                    font { family: Theme.body; pixelSize: 12; weight: tab.isCurrent ? Font.Medium : Font.Normal }
                    color: tab.isCurrent ? Theme.textOnSelected : Theme.textMuted
                }
            }
        }
    }
}
