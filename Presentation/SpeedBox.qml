import QtQuick
import QtQuick.Templates as T

T.ComboBox {
    id: root
    focusPolicy: Qt.TabFocus

    required property PlaybackController player

    model: [0.5, 0.75, 1, 1.25, 1.5, 2]
    displayText: label(player.speed)
    currentIndex: model.indexOf(player.speed)
    onActivated: index => player.speed = model[index]
    Accessible.name: qsTr("Playback speed")

    function label(speed: real): string {
        return (Number.isInteger(speed) ? speed.toFixed(1) : String(speed)) + "x";
    }

    implicitWidth: 72
    implicitHeight: 28

    background: Rectangle {
        radius: Theme.radius
        color: Theme.surfaceLowest
        border.width: Theme.borderWidth
        border.color: root.hovered || root.visualFocus ? Theme.accent : Theme.outlineVariant
    }
    contentItem: Text {
        leftPadding: 10
        verticalAlignment: Text.AlignVCenter
        text: root.displayText
        font { family: Theme.mono; pixelSize: 11 }
        color: Theme.text
    }
    indicator: Icon {
        x: root.width - width - 6
        y: (root.height - height) / 2
        name: "expand_more"
        size: 16
    }
    delegate: T.ItemDelegate {
        id: option
        required property int index
        required property real modelData
        width: root.width - 8
        height: 26
        highlighted: root.highlightedIndex === index
        background: Rectangle {
            radius: Theme.radiusSmall
            color: option.highlighted ? Theme.selected : "transparent"
        }
        contentItem: Text {
            leftPadding: 6
            verticalAlignment: Text.AlignVCenter
            text: root.label(option.modelData)
            font { family: Theme.mono; pixelSize: 11 }
            color: option.highlighted ? Theme.textOnSelected : Theme.text
        }
    }
    popup: T.Popup {
        // Opens upwards: the controls sit at the bottom of the window.
        y: -height - 4
        width: root.width
        padding: 4
        implicitHeight: contentItem.implicitHeight + 8
        background: Rectangle {
            radius: Theme.radius
            color: Theme.surface
            border.width: Theme.borderWidth
            border.color: Theme.outlineVariant
        }
        contentItem: ListView {
            implicitHeight: contentHeight
            model: root.popup.visible ? root.delegateModel : null
            currentIndex: root.highlightedIndex
        }
    }
}
