pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// The settings that an installed extension offers; by default those of the one
// open in Browse Online.
Panel {
    id: root

    required property ExtensionController extensions
    property string extensionId: extensions.sourceId
    property string extensionName: extensions.sourceName
    property bool changed: false

    width: 520
    title: qsTr("Settings of %1").arg(extensionName)
    onAboutToShow: {
        changed = false;
        extensions.loadOptions(extensionId);
    }
    onClosed: {
        // What it lists may differ now.
        if (changed && extensionId === extensions.sourceId)
            extensions.show(extensions.listing, extensions.query);
    }

    function change(key: string, value: var): void {
        changed = true;
        extensions.setOption(key, value);
    }

    Text {
        Layout.fillWidth: true
        visible: root.extensions.options.length === 0
        text: qsTr("This extension has no settings.")
        font { family: Theme.body; pixelSize: 14 }
        color: Theme.textMuted
    }
    Flickable {
        Layout.fillWidth: true
        implicitHeight: Math.min(column.height, 420)
        visible: root.extensions.options.length > 0
        contentHeight: column.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}

        Column {
            id: column
            width: parent.width - Theme.md
            spacing: Theme.md
            Repeater {
                // By number, so that changing a value keeps the controls.
                model: root.extensions.options.length
                Column {
                    id: option
                    required property int index
                    readonly property var entry: root.extensions.options[index] ?? { key: "", kind: "", title: "", summary: "", choices: [], value: "" }
                    width: parent.width
                    spacing: Theme.xs

                    Toggle {
                        visible: option.entry.kind === "switch"
                        width: parent.width
                        text: option.entry.title
                        checked: option.entry.value === true
                        onToggled: root.change(option.entry.key, checked)
                    }
                    Text {
                        visible: option.entry.kind !== "switch"
                        width: parent.width
                        text: option.entry.title
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font { family: Theme.body; pixelSize: 14 }
                        color: Theme.text
                    }
                    Text {
                        visible: text !== ""
                        width: parent.width
                        text: option.entry.summary
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font { family: Theme.body; pixelSize: 12 }
                        color: Theme.textMuted
                    }
                    Loader {
                        active: option.entry.kind === "choice"
                        visible: active
                        width: parent.width
                        sourceComponent: OptionBox {
                            options: option.entry.choices
                            current: option.entry.value
                            onSelected: value => root.change(option.entry.key, value)
                        }
                    }
                    Loader {
                        active: option.entry.kind === "text"
                        visible: active
                        width: parent.width
                        sourceComponent: SearchField {
                            iconName: "edit"
                            Accessible.name: option.entry.title
                            Component.onCompleted: text = option.entry.value ?? ""
                            onEditingFinished: if (text !== (option.entry.value ?? "")) root.change(option.entry.key, text)
                        }
                    }
                    Repeater {
                        model: option.entry.kind === "choices" ? option.entry.choices : []
                        Toggle {
                            required property var modelData
                            width: option.width
                            text: modelData.text
                            checked: (option.entry.value ?? []).includes(modelData.value)
                            onToggled: {
                                const others = (option.entry.value ?? []).filter(value => value !== modelData.value);
                                root.change(option.entry.key, checked ? [...others, modelData.value] : others);
                            }
                        }
                    }
                }
            }
        }
    }
    ActionButton {
        Layout.alignment: Qt.AlignRight
        large: true
        primary: true
        text: qsTr("Done")
        onClicked: {
            forceActiveFocus(); // Takes over what was typed.
            root.close();
        }
    }
}
