import QtQuick
import QtQuick.Layouts

// Asks before something that cannot be undone.
Panel {
    id: root

    property string text
    property string acceptText
    property var accepted: null

    function ask(title: string, text: string, acceptText: string, accepted: var): void {
        root.title = title;
        root.text = text;
        root.acceptText = acceptText;
        root.accepted = accepted;
        open();
    }

    Text {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: root.text
        font { family: Theme.body; pixelSize: 14 }
        color: Theme.textMuted
    }
    Row {
        Layout.alignment: Qt.AlignRight
        spacing: Theme.sm
        ActionButton { large: true; text: qsTr("Cancel"); onClicked: root.close() }
        ActionButton {
            large: true
            danger: true
            text: root.acceptText
            onClicked: {
                root.accepted();
                root.close();
            }
        }
    }
}
