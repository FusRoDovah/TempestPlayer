pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Who plays or voices whom in the title that is open in the catalog.
ColumnLayout {
    id: root
    required property CastController cast
    readonly property bool hasVoices: cast.languages.length > 0
    spacing: Theme.sm

    RowLayout {
        visible: root.cast.state === CastController.Found
        Layout.rightMargin: Theme.md
        Text {
            objectName: "castTitle"
            Layout.fillWidth: true
            text: root.cast.page !== "" ? root.cast.title : qsTr("%1, from %2").arg(root.cast.title).arg(root.cast.service)
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font { family: Theme.mono; pixelSize: 12 }
            color: Theme.textMuted
        }
        ActionButton {
            visible: root.cast.page !== ""
            text: root.cast.service
            Accessible.name: qsTr("Open the page at %1").arg(root.cast.service)
            icon.name: "open_in_new"
            onClicked: Qt.openUrlExternally(root.cast.page)
        }
        OptionBox {
            objectName: "castLanguage"
            visible: options.length > 1
            width: 150
            height: 32
            options: root.cast.languages
            current: root.cast.language
            Accessible.name: qsTr("Language of the voices")
            onSelected: value => root.cast.language = value
        }
    }
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        text: root.cast.state === CastController.Loading ? qsTr("Looking for the cast...")
            : root.cast.state === CastController.NothingFound ? qsTr("No cast was found for this title.")
            : root.cast.state === CastController.Failed ? qsTr("The service that knows the cast did not answer.") : ""
        wrapMode: Text.Wrap
        font { family: Theme.body; pixelSize: 14 }
        color: root.cast.state === CastController.Failed ? Theme.danger : Theme.textMuted
    }
    ActionButton {
        visible: root.cast.state === CastController.Failed
        text: qsTr("Try Again")
        icon.name: "refresh"
        onClicked: root.cast.load()
    }
    ListView {
        id: list
        objectName: "castPeople"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: Theme.xs
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}
        model: root.cast.people
        delegate: Rectangle {
            id: person
            required property var modelData
            width: list.width - Theme.md
            height: 60
            radius: Theme.radius
            color: Theme.surface
            border.width: Theme.borderWidth
            border.color: Theme.outlineVariant
            RowLayout {
                anchors { fill: parent; leftMargin: Theme.sm; rightMargin: Theme.sm }
                spacing: Theme.sm
                CoverArt { implicitWidth: 36; implicitHeight: 48; placeholder: "person"; source: person.modelData.picture }
                Lines { title: person.modelData.title; details: person.modelData.details }
                Lines {
                    visible: root.hasVoices
                    title: person.modelData.actor || "–"
                    details: root.cast.language
                    alignment: Text.AlignRight
                }
                CoverArt { visible: root.hasVoices; implicitWidth: 36; implicitHeight: 48; placeholder: "person"; source: person.modelData.actorPicture }
            }
        }
    }

    component Lines: Column {
        id: lines
        property string title
        property string details
        property int alignment: Text.AlignLeft
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Text {
            width: parent.width
            text: lines.title
            textFormat: Text.PlainText
            elide: Text.ElideRight
            horizontalAlignment: lines.alignment
            font { family: Theme.body; pixelSize: 14 }
            color: Theme.text
        }
        Text {
            width: parent.width
            visible: text !== ""
            text: lines.details
            textFormat: Text.PlainText
            elide: Text.ElideRight
            horizontalAlignment: lines.alignment
            font { family: Theme.mono; pixelSize: 11 }
            color: Theme.textMuted
        }
    }
}
