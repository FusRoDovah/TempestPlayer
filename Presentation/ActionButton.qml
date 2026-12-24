import QtQuick
import QtQuick.Templates as T

// A bordered button with an icon and text.
T.AbstractButton {
    id: root
    focusPolicy: Qt.TabFocus

    property bool highlighted: false
    property bool primary: false ///< The main action of a page.
    property bool large: false
    property bool danger: false
    property bool active: false ///< Switched on.
    readonly property color contentColor: primary ? Theme.textOnAccent : danger ? Theme.danger : highlighted ? Theme.textOnSelected : active ? Theme.accent : Theme.text

    implicitWidth: contentItem.implicitWidth + leftPadding + rightPadding
    implicitHeight: large ? 36 : 28
    leftPadding: large ? Theme.md : Theme.sm + 2
    rightPadding: leftPadding
    opacity: enabled ? 1 : 0.4
    Accessible.name: text
    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Rectangle {
        radius: Theme.radius
        color: root.primary ? Theme.accent : root.danger ? Theme.dangerSurface : root.highlighted ? Theme.selected : Theme.surfaceHigh
        border.width: Theme.borderWidth
        border.color: root.hovered || root.visualFocus || root.active ? (root.primary ? Theme.text : Theme.accent)
                    : root.primary ? Theme.accent : root.danger ? Theme.dangerOutline
                    : root.highlighted ? Theme.selected : Theme.outlineVariant
        Behavior on border.color { ColorAnimation { duration: Theme.stateChange } }
    }
    contentItem: Row {
        spacing: Theme.xs + 2
        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: root.icon.name
            size: root.large ? 18 : 16
            visible: name !== ""
            filled: root.active
            color: root.primary || root.danger || root.highlighted ? root.contentColor : Theme.accent
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            font.family: Theme.body
            font.weight: Font.Medium
            font.pixelSize: root.large ? 14 : 12
            color: root.contentColor
        }
    }
}
