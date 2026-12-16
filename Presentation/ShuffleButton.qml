import QtQuick

IconButton {
    required property PlaybackController player

    label: player.shuffle ? qsTr("Shuffle is on") : qsTr("Shuffle is off")
    icon.name: "shuffle"
    active: player.shuffle
    onClicked: player.shuffle = !player.shuffle
}
