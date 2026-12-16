import QtQuick

Row {
    id: root

    required property PlaybackController player
    property bool compact: false ///< Only the mute button.
    property bool showPercent: false
    property int sliderWidth: 112
    readonly property real shownVolume: player.muted ? 0 : player.volume

    spacing: Theme.xs

    IconButton {
        anchors.verticalCenter: parent.verticalCenter
        label: root.player.muted ? qsTr("Unmute") : qsTr("Mute")
        icon.name: root.shownVolume === 0 ? "volume_off" : root.shownVolume < 0.5 ? "volume_down" : "volume_up"
        onClicked: root.player.muted = !root.player.muted
    }
    ValueSlider {
        visible: !root.compact
        anchors.verticalCenter: parent.verticalCenter
        width: root.sliderWidth
        stepSize: 0.05
        Accessible.name: qsTr("Volume")
        value: root.shownVolume
        onMoved: root.player.volume = value
    }
    Text {
        visible: root.showPercent
        anchors.verticalCenter: parent.verticalCenter
        width: 36
        horizontalAlignment: Text.AlignRight
        text: Math.round(root.shownVolume * 100) + "%"
        font { family: Theme.mono; pixelSize: 11 }
        color: Theme.textMuted
    }
}
