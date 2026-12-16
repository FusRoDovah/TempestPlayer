import QtQuick

IconButton {
    required property PlaybackController player
    readonly property int mode: player.repeat

    label: mode === PlaybackController.RepeatOne ? qsTr("Repeating this track")
         : mode === PlaybackController.RepeatAll ? qsTr("Repeating the queue") : qsTr("Repeat is off")
    icon.name: mode === PlaybackController.RepeatOne ? "repeat_one" : "repeat"
    active: mode !== PlaybackController.RepeatOff
    onClicked: player.repeat = (mode + 1) % 3
}
