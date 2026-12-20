pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts

// Edits the tags inside the files of one or more tracks.
Panel {
    id: root

    required property TagController tags
    readonly property bool single: tags.count === 1

    objectName: "tagEditor"
    title: single ? qsTr("Edit tags") : qsTr("Edit tags of %1 tracks").arg(tags.count)
    width: Math.min(640, parent.width - 2 * Theme.md)

    function save(): void {
        const values = {};
        for (const field of [titleField, artistsField, albumField, albumArtistField, genresField, yearField, trackField, discField]) {
            if (field.visible)
                values[field.key] = field.text;
        }
        tags.save(values);
    }

    Connections {
        target: root.tags
        function onLoaded() {
            root.open();
            (root.single ? titleField : artistsField).focusField();
        }
        function onFinished() { root.close(); }
    }

    component Field: ColumnLayout {
        id: field
        required property string key
        required property string label
        property bool number: false
        property alias text: input.text
        property alias maximumLength: input.maximumLength

        function focusField(): void { input.forceActiveFocus(); }

        spacing: Theme.xs
        Layout.fillWidth: true
        Text {
            text: field.label
            font { family: Theme.body; pixelSize: 12; weight: Font.Medium }
            color: Theme.textMuted
        }
        SearchField {
            id: input
            Layout.fillWidth: true
            iconName: ""
            leftPadding: 12
            maximumLength: 500
            enabled: !root.tags.saving
            placeholderText: root.tags.mixed.includes(field.key) ? qsTr("Different values") : ""
            Accessible.name: field.label
            inputMethodHints: field.number ? Qt.ImhDigitsOnly : Qt.ImhNone
            validator: field.number ? digits : null
            onAccepted: root.save()
            Keys.onEscapePressed: root.close()
        }
        RegularExpressionValidator { id: digits; regularExpression: /\d*/ }
        Connections {
            target: root.tags
            function onChanged() { input.text = root.tags.values[field.key] ?? ""; }
        }
    }

    RowLayout {
        spacing: Theme.lg
        ColumnLayout {
            Layout.alignment: Qt.AlignTop
            spacing: Theme.sm
            CoverArt {
                implicitWidth: 160
                implicitHeight: 160
                source: root.tags.cover
            }
            Text {
                Layout.preferredWidth: 160
                visible: root.tags.coverMixed
                wrapMode: Text.Wrap
                text: qsTr("The tracks have different covers.")
                font { family: Theme.body; pixelSize: 12 }
                color: Theme.textMuted
            }
            ActionButton {
                enabled: !root.tags.saving
                text: qsTr("Choose Cover...")
                icon.name: "folder_open"
                onClicked: coverDialog.open()
            }
            ActionButton {
                visible: root.tags.coverMixed || root.tags.cover.toString() !== ""
                enabled: !root.tags.saving
                text: qsTr("Remove Cover")
                icon.name: "close"
                onClicked: root.tags.removeCover()
            }
        }
        ColumnLayout {
            spacing: Theme.sm
            Field { id: titleField; key: "title"; label: qsTr("Title"); visible: root.single }
            Field { id: artistsField; key: "artists"; label: qsTr("Artists, separated by ;") }
            Field { id: albumField; key: "album"; label: qsTr("Album") }
            Field { id: albumArtistField; key: "albumArtist"; label: qsTr("Album artist") }
            Field { id: genresField; key: "genres"; label: qsTr("Genres, separated by ;") }
            RowLayout {
                spacing: Theme.sm
                Field { id: yearField; key: "year"; label: qsTr("Year"); number: true; maximumLength: 4; Layout.preferredWidth: 1 }
                Field { id: trackField; key: "trackNumber"; label: qsTr("Track"); number: true; maximumLength: 4; Layout.preferredWidth: 1; visible: root.single }
                Field { id: discField; key: "discNumber"; label: qsTr("Disc"); number: true; maximumLength: 3; Layout.preferredWidth: 1 }
            }
        }
    }
    RowLayout {
        spacing: Theme.sm
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: root.tags.saving ? qsTr("Saving %1 of %2...").arg(root.tags.savedCount).arg(root.tags.count)
                                   : qsTr("This changes the music files themselves.")
            font { family: Theme.body; pixelSize: 12 }
            color: Theme.textMuted
        }
        ActionButton { large: true; text: root.tags.saving ? qsTr("Close") : qsTr("Cancel"); onClicked: root.close() }
        ActionButton { large: true; primary: true; enabled: !root.tags.saving; text: qsTr("Save"); onClicked: root.save() }
    }
    FileDialog {
        id: coverDialog
        title: qsTr("Choose a cover")
        nameFilters: [qsTr("Pictures") + " (*.jpg *.jpeg *.png *.webp *.bmp)", qsTr("All files") + " (*)"]
        onAccepted: root.tags.chooseCover(selectedFile)
    }
}
