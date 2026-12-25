pragma ComponentBehavior: Bound
import QtQuick

// The settings that an installed extension offers.
Sheet {
    id: root
    required property var extensions
    property string extensionId
    property string extensionName
    property bool changed: false

    function ask(id: string, name: string): void {
        extensionId = id;
        extensionName = name;
        changed = false;
        extensions.loadOptions(id);
        open();
    }
    function change(key: string, value: var): void {
        changed = true;
        extensions.setOption(key, value);
    }
    title: qsTr("Settings of %1").arg(extensionName)
    contentSpacing: 16
    onClosed: {
        if (changed && extensionId === extensions.sourceId)
            extensions.show(extensions.listing, extensions.query); // What it lists may differ now.
    }

    AppText { width: parent.width; visible: root.extensions.options.length === 0; muted: true; text: qsTr("This extension has no settings.") }
    Repeater {
        // By number, so that changing a value keeps the controls.
        model: root.extensions.options.length
        Column {
            id: option
            required property int index
            readonly property var entry: root.extensions.options[index] ?? { key: "", kind: "", title: "", summary: "", choices: [], value: "" }
            width: parent.width
            spacing: 4
            Toggle {
                visible: option.entry.kind === "switch"
                width: parent.width
                text: option.entry.title
                details: option.entry.summary
                checked: option.entry.value === true
                onToggled: root.change(option.entry.key, checked)
            }
            AppText { visible: option.entry.kind !== "switch"; width: parent.width; text: option.entry.title; color: Style.accent }
            AppText { visible: option.entry.kind !== "switch" && text !== ""; width: parent.width; muted: true; text: option.entry.summary }
            Loader {
                active: option.entry.kind === "text"
                visible: active
                width: parent.width
                sourceComponent: Field {
                    Component.onCompleted: text = option.entry.value ?? ""
                    onEditingFinished: if (text !== (option.entry.value ?? "")) root.change(option.entry.key, text)
                }
            }
            ChoiceList {
                visible: option.entry.kind === "choice" || option.entry.kind === "choices"
                several: option.entry.kind === "choices"
                options: visible ? option.entry.choices : []
                current: option.entry.value
                onSelected: value => {
                    if (!several)
                        return root.change(option.entry.key, value);
                    const before = option.entry.value ?? [];
                    root.change(option.entry.key, before.includes(value) ? before.filter(other => other !== value) : [...before, value]);
                }
            }
        }
    }
}
