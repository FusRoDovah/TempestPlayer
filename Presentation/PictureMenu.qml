import QtQuick
import QtQuick.Templates as T

// Shape of the video's picture, single pictures and screenshots.
T.Popup {
    id: root

    required property PictureController picture

    objectName: "pictureMenu"
    width: 396
    height: implicitContentHeight + 2 * padding
    padding: Theme.md
    margins: Theme.sm
    // It leaves the keyboard to the shortcuts, so that they work while it is
    // open: the shell closes it on Escape. The button behind it closes it too.
    closePolicy: T.Popup.CloseOnPressOutsideParent
    background: Rectangle { radius: Theme.radiusLarge; color: Theme.surfaceHigh; border.width: Theme.borderWidth; border.color: Theme.outlineVariant }

    component Heading: Text {
        font { family: Theme.body; pixelSize: 12; weight: Font.Medium }
        color: Theme.textMuted
    }

    contentItem: Column {
        spacing: Theme.sm
        Heading { text: qsTr("Aspect ratio") }
        TabStrip {
            options: root.picture.aspects
            current: root.picture.aspect
            onSelected: value => root.picture.aspect = value
        }
        Heading { topPadding: Theme.xs; text: qsTr("Crop") }
        TabStrip {
            options: root.picture.crops
            current: root.picture.crop
            onSelected: value => root.picture.crop = value
        }
        Heading { topPadding: Theme.xs; text: qsTr("Single pictures") }
        Row {
            spacing: Theme.sm
            ActionButton { text: qsTr("Previous"); icon.name: "chevron_left"; onClicked: root.picture.step(false) }
            ActionButton { text: qsTr("Next"); icon.name: "chevron_right"; onClicked: root.picture.step(true) }
        }
        Heading { topPadding: Theme.xs; text: qsTr("Screenshots") }
        Toggle {
            width: parent.width
            text: qsTr("With subtitles")
            checked: root.picture.withSubtitles
            onToggled: root.picture.withSubtitles = checked
        }
        ActionButton {
            text: qsTr("Open Folder")
            icon.name: "folder_open"
            onClicked: Qt.openUrlExternally(root.picture.screenshotFolder())
        }
    }
}
