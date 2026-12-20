import QtQuick

// Chooses the status of an anime on the user's list.
SelectBox {
    id: root

    /// What the list says, as AnimeSyncController.Status.
    required property int wanted
    signal chosen(int status)

    Accessible.name: qsTr("Status on AniList")
    textRole: "text"
    // In the order of AnimeSyncController.Status.
    model: [qsTr("Not on the list"), qsTr("Watching"), qsTr("Planned"), qsTr("Paused"), qsTr("Dropped"), qsTr("Completed"),
            qsTr("Rewatching")].map(text => ({ text }))
    currentIndex: wanted
    onActivated: index => {
        chosen(index);
        currentIndex = Qt.binding(() => wanted); // Shows what the service has.
    }
}
