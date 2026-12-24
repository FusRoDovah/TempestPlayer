import QtQuick
import QtQuick.Templates as T

// A drop-down list.
T.ComboBox {
    id: root
    focusPolicy: Qt.TabFocus

    property bool opensUpwards: false

    implicitWidth: 176
    implicitHeight: 32
    leftPadding: Theme.md
    rightPadding: 32
    font { family: Theme.body; pixelSize: 13 }
    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.width: Theme.borderWidth
        border.color: root.hovered || root.visualFocus || root.popup.visible ? Theme.accent : Theme.outlineVariant
    }
    contentItem: Text {
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        text: root.displayText
        textFormat: Text.PlainText
        font: root.font
        color: Theme.text
    }
    indicator: Icon {
        x: root.width - width - Theme.sm
        anchors.verticalCenter: parent.verticalCenter
        name: "expand_more"
    }
    delegate: T.ItemDelegate {
        id: option
        required property int index
        required property var modelData
        width: ListView.view.width
        implicitHeight: 32
        highlighted: root.highlightedIndex === index
        Accessible.name: label.text
        background: Rectangle { radius: Theme.radiusSmall; color: option.highlighted ? Theme.selected : "transparent" }
        contentItem: Text {
            id: label
            leftPadding: Theme.sm
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            text: option.modelData[root.textRole]
            textFormat: Text.PlainText
            font: root.font
            color: option.highlighted ? Theme.textOnSelected : Theme.text
        }
    }
    popup: T.Popup {
        y: root.opensUpwards ? -height - Theme.xs : root.height + Theme.xs
        width: root.width
        height: Math.min(contentItem.implicitHeight + 2 * padding, 300)
        padding: Theme.xs
        background: Rectangle { radius: Theme.radius; color: Theme.surfaceHigh; border.width: Theme.borderWidth; border.color: Theme.outlineVariant }
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: root.delegateModel
            currentIndex: root.highlightedIndex
        }
    }
}
