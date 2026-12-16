import QtQuick
import QtQuick.Layouts

// Asks for a name.
Panel {
    id: root

    property string acceptText: qsTr("Create")
    property var accepted: null

    /// Calls the function with the name if the user confirms.
    function ask(title: string, acceptText: string, name: string, accepted: var): void {
        root.title = title;
        root.acceptText = acceptText;
        root.accepted = accepted;
        field.text = name;
        open();
        field.forceActiveFocus();
        field.selectAll();
    }
    function accept(): void {
        if (field.text.trim() === "")
            return;
        root.accepted(field.text);
        close();
    }

    SearchField {
        id: field
        Layout.fillWidth: true
        iconName: "edit"
        placeholderText: qsTr("Name")
        maximumLength: 200
        onAccepted: root.accept()
        Keys.onEscapePressed: root.close()
    }
    Row {
        Layout.alignment: Qt.AlignRight
        spacing: Theme.sm
        ActionButton { large: true; text: qsTr("Cancel"); onClicked: root.close() }
        ActionButton { large: true; primary: true; enabled: field.text.trim() !== ""; text: root.acceptText; onClicked: root.accept() }
    }
}
