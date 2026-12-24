import QtQuick
import QtQuick.Templates as T

// What can be done with a video of the library.
T.Popup {
    id: root

    required property VideoController videos
    property string videoId
    property string title
    property url source
    property bool started: false
    property bool watched: false

    /// Opens at a position in the window.
    /// The item has the properties of a VideoRow.
    function openFor(row: var, position: point): void {
        videoId = row.videoId;
        title = row.title;
        source = row.source;
        started = row.started;
        watched = row.watched;
        open();
        x = Math.min(position.x, parent.width - width - Theme.sm);
        y = Math.min(position.y, parent.height - height - Theme.sm);
    }

    parent: T.Overlay.overlay
    width: 240
    height: implicitContentHeight + 2 * padding
    padding: Theme.xs
    focus: true
    background: Rectangle { radius: Theme.radius; color: Theme.surfaceHigh; border.width: Theme.borderWidth; border.color: Theme.outlineVariant }

    contentItem: Column {
        MenuEntry {
            visible: root.started
            text: qsTr("Play from the Beginning"); icon.name: "replay"
            onClicked: { root.videos.startOver(root.source, root.title); root.close(); }
        }
        MenuEntry {
            visible: root.started || !root.watched
            text: qsTr("Mark as Watched"); icon.name: "check_circle"
            onClicked: { root.videos.setWatched(root.videoId, true); root.close(); }
        }
        MenuEntry {
            visible: root.started || root.watched
            text: qsTr("Mark as Unwatched"); icon.name: "radio_button_unchecked"
            onClicked: { root.videos.setWatched(root.videoId, false); root.close(); }
        }
    }
}
