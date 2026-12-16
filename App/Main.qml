import QtQuick

Window {
    width: 1280
    height: 800
    visible: true
    title: Application.name
    color: "#080F11"

    Text {
        anchors.centerIn: parent
        text: Application.name + " " + Application.version
        color: "#DCE4E5"
        font.pixelSize: 24
    }
}
