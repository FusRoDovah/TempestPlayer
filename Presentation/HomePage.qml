import QtQuick

// Shown until there is a library to list here.
Item {
    id: root

    required property bool hasMusic
    signal openRequested()
    signal musicRequested()

    Column {
        anchors.centerIn: parent
        spacing: Theme.md

        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 150; height: 110
            source: "Images/slime.svg"
            sourceSize: Qt.size(300, 220)
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.hasMusic ? qsTr("Ready when you are") : qsTr("Nothing here yet")
            font { family: Theme.headline; pixelSize: 24; variableAxes: ({ "wght": 700 }); letterSpacing: -0.25 }
            color: Theme.text
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Open a music or video file, or drop one anywhere in this window.")
            font { family: Theme.body; pixelSize: 14 }
            color: Theme.textMuted
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Theme.sm
            ActionButton {
                large: true
                highlighted: true
                text: qsTr("Open File")
                icon.name: "folder_open"
                onClicked: root.openRequested()
            }
            ActionButton {
                large: true
                text: root.hasMusic ? qsTr("Your Music") : qsTr("Set Up Your Music")
                icon.name: "library_music"
                onClicked: root.musicRequested()
            }
        }
    }
}
