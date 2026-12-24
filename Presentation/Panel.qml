import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// A small dialog in the middle of the window.
T.Popup {
    id: root

    property alias title: heading.text
    default property alias content: body.data

    parent: T.Overlay.overlay
    x: Math.round((parent.width - width) / 2)
    y: Math.round((parent.height - height) / 2)
    width: 400
    height: implicitContentHeight + 2 * padding
    padding: Theme.lg
    modal: true
    focus: true
    T.Overlay.modal: Rectangle { color: "#99000000" }

    background: Rectangle { radius: Theme.radiusLarge; color: Theme.surface; border.width: Theme.borderWidth; border.color: Theme.outlineVariant }
    contentItem: ColumnLayout {
        id: body
        spacing: Theme.md
        Text {
            id: heading
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
            color: Theme.text
        }
    }
}
