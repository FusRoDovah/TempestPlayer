pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// Who plays or voices whom in the title that is open.
Sheet {
    id: root
    required property var cast
    readonly property bool hasVoices: cast.languages.length > 0
    // As in CastController.
    readonly property int loading: 1
    readonly property int found: 2
    readonly property int nothingFound: 3
    readonly property int failed: 4

    // What was found, to notice a mix-up.
    title: cast.state === found ? qsTr("Cast of %1").arg(cast.title) : qsTr("Cast")
    contentSpacing: 12
    onAboutToShow: cast.load()
    fixed: ListView {
        visible: count > 1
        width: parent.width
        height: visible ? 40 : 0
        orientation: ListView.Horizontal
        spacing: 8
        clip: true
        model: root.cast.languages
        delegate: Chip {
            required property var modelData
            text: modelData.text
            chosen: root.cast.language === modelData.value
            onClicked: root.cast.language = modelData.value
        }
    }

    BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; palette.dark: Style.accent; running: root.cast.state === root.loading; visible: running }
    AppText {
        width: parent.width
        visible: text !== ""
        muted: true
        text: root.cast.state === root.nothingFound ? qsTr("No cast was found for this title.")
            : root.cast.state === root.failed ? qsTr("The service that knows the cast did not answer.") : ""
    }
    BigButton { visible: root.cast.state === root.failed; symbol: "refresh"; text: qsTr("Try Again"); onClicked: root.cast.load() }
    Repeater {
        model: root.cast.people
        Item {
            id: person
            required property var modelData
            width: parent.width
            height: Math.max(64, names.height, voice.height)
            Face { id: picture; source: person.modelData.picture }
            Lines {
                id: names
                anchors { left: picture.right; leftMargin: 10; right: root.hasVoices ? parent.horizontalCenter : parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
                title: person.modelData.title
                details: person.modelData.details
            }
            Lines {
                id: voice
                visible: root.hasVoices
                anchors { left: parent.horizontalCenter; leftMargin: 4; right: actorPicture.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
                alignment: Text.AlignRight
                title: person.modelData.actor || "–"
            }
            Face { id: actorPicture; visible: root.hasVoices; anchors.right: parent.right; source: person.modelData.actorPicture }
        }
    }
    AppText {
        width: parent.width
        visible: root.cast.state === root.found && root.cast.page === ""
        muted: true
        font.pixelSize: 13
        text: qsTr("From %1").arg(root.cast.service)
    }
    BigButton { visible: root.cast.page !== ""; symbol: "open_in_new"; text: qsTr("Open at %1").arg(root.cast.service); onClicked: Qt.openUrlExternally(root.cast.page) }

    component Face: Rectangle {
        id: face
        property string source
        width: 48; height: 64; radius: 6
        color: Style.surfaceHigh
        Text { anchors.centerIn: parent; visible: image.status !== Image.Ready; text: "person"; font { family: Style.icons; pixelSize: 24 } color: Style.outline }
        Image { id: image; anchors.fill: parent; source: face.source; sourceSize: Qt.size(144, 192); fillMode: Image.PreserveAspectCrop; asynchronous: true }
    }
    component Lines: Column {
        id: lines
        property string title
        property string details
        property int alignment: Text.AlignLeft
        AppText { width: parent.width; text: lines.title; horizontalAlignment: lines.alignment; maximumLineCount: 2; elide: Text.ElideRight; font.pixelSize: 15 }
        AppText { width: parent.width; visible: text !== ""; text: lines.details; muted: true; horizontalAlignment: lines.alignment; maximumLineCount: 2; elide: Text.ElideRight; font.pixelSize: 13 }
    }
}
