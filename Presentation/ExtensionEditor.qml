pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// Where the user writes an extension of their own.
Item {
    id: root

    required property ExtensionController extensions
    required property ConfirmDialog confirmDialog
    property bool isOpen: false
    property string extensionId
    property var saved: ({})
    property int exampleIndex: 0
    readonly property bool changed: isOpen && (saved.name !== name.text || saved.language !== language.text
                                               || saved.website !== website.text || saved.script !== script.text)
    signal catalogRequested(string id)

    function edit(id: string): void {
        saved = extensions.draft(id);
        extensionId = saved.id;
        name.text = saved.name;
        language.text = saved.language;
        website.text = saved.website;
        script.text = saved.script;
        exampleIndex = 0;
        extensions.closeDraft();
        isOpen = true;
        name.forceActiveFocus();
    }
    function save(): void {
        const draft = { id: extensionId, name: name.text, language: language.text, website: website.text, script: script.text };
        const id = extensions.saveDraft(draft);
        if (id !== "") {
            extensionId = id;
            saved = draft;
        }
    }
    // Replaces the script of a new plugin with another example.
    function startFrom(index: int): void {
        const all = extensions.examples();
        const chosen = all[index];
        const apply = () => {
            exampleIndex = index;
            script.text = chosen.script;
            if (all.some(example => example.website === website.text.trim()))
                website.text = chosen.website;
            // Nothing written yet, so nothing to lose when leaving.
            saved = Object.assign({}, saved, { script: chosen.script, website: website.text });
        };
        if (all.some(example => example.script === script.text))
            apply();
        else
            confirmDialog.ask(qsTr("Start again from the %1?").arg(chosen.name.toLowerCase()),
                              qsTr("What you wrote is replaced."), qsTr("Replace"), apply);
    }
    function close(): void {
        const leave = () => {
            isOpen = false;
            extensions.closeDraft();
        };
        if (changed)
            confirmDialog.ask(qsTr("Discard your changes?"), qsTr("What you wrote since you last saved is lost."), qsTr("Discard"), leave);
        else
            leave();
    }

    Keys.onPressed: event => {
        if (event.key === Qt.Key_S && event.modifiers === Qt.ControlModifier) {
            save();
            event.accepted = true;
        }
    }

    PageHeader {
        id: header
        width: parent.width
        title: root.extensionId === "" ? qsTr("New Extension") : qsTr("Edit Extension")
        canGoBack: true
        onBackRequested: root.close()
        ActionButton {
            large: true
            visible: root.extensionId !== ""
            enabled: !root.changed
            text: qsTr("Open in Browse Online")
            icon.name: "travel_explore"
            onClicked: root.catalogRequested(root.extensionId)
        }
        ActionButton {
            large: true
            highlighted: true
            enabled: root.extensions.draftState !== ExtensionController.DraftTesting
            text: root.extensions.draftState === ExtensionController.DraftTesting ? qsTr("Testing...") : qsTr("Save and Test")
            icon.name: "save"
            onClicked: root.save()
        }
    }
    ColumnLayout {
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom; margins: Theme.lg }
        spacing: Theme.md
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.sm
            SearchField {
                id: name
                Layout.fillWidth: true
                Layout.preferredWidth: 2
                implicitHeight: 36
                iconName: "extension"
                placeholderText: qsTr("Name")
                maximumLength: 80
            }
            SearchField {
                id: website
                Layout.fillWidth: true
                Layout.preferredWidth: 3
                implicitHeight: 36
                iconName: "link"
                inputMethodHints: Qt.ImhUrlCharactersOnly
                placeholderText: qsTr("Address of your server (this.source.baseUrl)")
            }
            SelectBox {
                id: exampleBox
                objectName: "exampleBox"
                visible: root.extensionId === ""
                Accessible.name: qsTr("Start from")
                implicitWidth: 180
                implicitHeight: 36
                textRole: "name"
                model: root.extensions.examples()
                currentIndex: root.exampleIndex
                onActivated: index => {
                    currentIndex = Qt.binding(() => root.exampleIndex);
                    root.startFrom(index);
                }
            }
            SearchField {
                id: language
                Layout.preferredWidth: 120
                implicitHeight: 36
                iconName: "language"
                placeholderText: qsTr("Language")
                maximumLength: 10
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radius
            color: Theme.surfaceLowest
            border.width: Theme.borderWidth
            border.color: script.activeFocus ? Theme.accent : Theme.outlineVariant
            Flickable {
                id: view
                anchors { fill: parent; margins: Theme.borderWidth }
                clip: true
                contentWidth: Math.max(width, script.implicitWidth)
                contentHeight: Math.max(height, script.implicitHeight)
                boundsBehavior: Flickable.StopAtBounds
                // Selecting text with the mouse must not move it.
                interactive: false
                T.ScrollBar.vertical: Scroller {}
                WheelHandler {
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                    onWheel: event => {
                        view.contentY = Math.max(0, Math.min(view.contentHeight - view.height, view.contentY - event.angleDelta.y));
                    }
                }
                function follow(area: rect): void {
                    const gap = Theme.md;
                    if (area.y < contentY + gap)
                        contentY = Math.max(0, area.y - gap);
                    else if (area.y + area.height > contentY + height - gap)
                        contentY = Math.min(contentHeight - height, area.y + area.height + gap - height);
                    if (area.x < contentX + gap)
                        contentX = Math.max(0, area.x - gap);
                    else if (area.x > contentX + width - gap)
                        contentX = Math.min(contentWidth - width, area.x + gap - width);
                }
                T.TextArea {
                    id: script
                    objectName: "extensionScript"
                    width: view.contentWidth
                    height: view.contentHeight
                    implicitWidth: contentWidth + leftPadding + rightPadding
                    implicitHeight: contentHeight + topPadding + bottomPadding
                    padding: Theme.md
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.NoWrap
                    selectByMouse: true
                    persistentSelection: true
                    font { family: Theme.mono; pixelSize: 13 }
                    color: Theme.text
                    selectionColor: Theme.selected
                    selectedTextColor: Theme.textOnSelected
                    Accessible.name: qsTr("Script of the extension")
                    onCursorRectangleChanged: if (activeFocus) view.follow(cursorRectangle)
                    Keys.onEscapePressed: focus = false
                    Keys.onTabPressed: insert(cursorPosition, "    ")
                    Keys.onReturnPressed: {
                        // The next line starts below this one.
                        const line = getText(0, cursorPosition).split(/[\n\u2029]/).pop();
                        const indent = line.match(/^ */)[0];
                        if (selectedText !== "")
                            remove(selectionStart, selectionEnd);
                        insert(cursorPosition, "\n" + indent);
                    }
                }
            }
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            maximumLineCount: 4
            elide: Text.ElideRight
            text: root.extensions.draftResult !== "" ? root.extensions.draftResult
                : (root.extensionId === "" ? root.extensions.examples()[root.exampleIndex].description + " " : "") + qsTr("Extensions are written in JavaScript, in the format of Mangayomi. The examples work as they are: save one, then open it in Browse Online.")
            font { family: Theme.body; pixelSize: 13 }
            color: root.extensions.draftState === ExtensionController.DraftFails ? Theme.danger
                 : root.extensions.draftState === ExtensionController.DraftWorks ? Theme.accent : Theme.textMuted
        }
    }
}
