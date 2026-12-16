import QtQuick

// Explains an empty page.
Column {
    id: root

    property alias icon: icon.name
    property alias title: title.text
    property alias text: body.text

    width: 440
    spacing: Theme.md
    Icon { id: icon; anchors.horizontalCenter: parent.horizontalCenter; size: 48; color: Theme.accent }
    Text {
        id: title
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
        color: Theme.text
    }
    Text {
        id: body
        width: parent.width
        visible: text !== ""
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        font { family: Theme.body; pixelSize: 14 }
        color: Theme.textMuted
    }
}
