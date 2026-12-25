import QtQuick
import QtQuick.Controls.Basic

// Slides up from the bottom. Main.qml closes it when the user goes back.
Popup {
    id: root
    property string title
    default property alias content: body.data
    property alias contentSpacing: body.spacing
    /// Stays in place below the title while the rest scrolls.
    property alias fixed: pinned.data
    /// Content that scrolls by itself, below the title.
    property real wanted: body.implicitHeight

    parent: Overlay.overlay
    x: (parent.width - width) / 2
    y: parent.height - height
    width: Math.min(parent.width, 560)
    height: Math.min(parent.height * 0.85, heading.height + pinned.childrenRect.height + wanted + topPadding + bottomPadding + Style.gap)
    padding: Style.gap
    topPadding: 16
    bottomPadding: Style.gap + parent.SafeArea.margins.bottom
    modal: true
    focus: true
    closePolicy: Popup.CloseOnPressOutside
    onAboutToShow: Style.openSheet = root
    onAboutToHide: if (Style.openSheet === root) Style.openSheet = null
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 120 } }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: 100 } }
    Overlay.modal: Rectangle { color: "#A0000000" }
    background: Rectangle {
        color: Style.surface
        topLeftRadius: 18
        topRightRadius: 18
    }
    contentItem: Item {
        AppText {
            id: heading
            width: parent.width
            text: root.title
            maximumLineCount: 2
            elide: Text.ElideRight
            font { family: Style.headline; pixelSize: 19 }
        }
        Item {
            id: pinned
            anchors { top: heading.bottom; topMargin: height > 0 ? Style.gap : 0; left: parent.left; right: parent.right }
            height: childrenRect.height
        }
        Flickable {
            anchors { top: pinned.bottom; topMargin: Style.gap; left: parent.left; right: parent.right; bottom: parent.bottom }
            contentHeight: body.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            Column { id: body; width: parent.width; spacing: 4 }
        }
    }
}
