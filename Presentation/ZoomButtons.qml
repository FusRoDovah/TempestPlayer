import QtQuick

// Sizes the cards of the library; also Ctrl + plus or minus. Pages forward
// Ctrl + mouse wheel to zoomBy().
Row {
    id: root

    required property LibraryController library

    function zoomBy(step: real): void {
        library.zoom = Math.round((library.zoom + step) * 4) / 4;
    }

    spacing: Theme.xs
    Shortcut { sequences: [StandardKey.ZoomIn, "Ctrl+="]; enabled: root.visible; onActivated: root.zoomBy(0.25) }
    Shortcut { sequences: [StandardKey.ZoomOut]; enabled: root.visible; onActivated: root.zoomBy(-0.25) }
    IconButton {
        anchors.verticalCenter: parent.verticalCenter
        label: qsTr("Smaller")
        icon.name: "zoom_out"
        enabled: root.library.zoom > 0.5
        onClicked: root.zoomBy(-0.25)
    }
    IconButton {
        anchors.verticalCenter: parent.verticalCenter
        label: qsTr("Larger")
        icon.name: "zoom_in"
        enabled: root.library.zoom < 2
        onClicked: root.zoomBy(0.25)
    }
}
