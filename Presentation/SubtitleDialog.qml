pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

// How subtitles look, with an example that follows every change.
Panel {
    id: root

    required property SubtitleStyleController look

    title: qsTr("How Subtitles Look")
    width: 760

    function percent(value: real): string { return Math.round(value * 100) + " %"; }

    component Heading: Text {
        font { family: Theme.body; pixelSize: 14; weight: Font.Medium }
        color: Theme.accent
    }
    component Value: RowLayout {
        id: line
        property string text
        property string shown
        property alias from: slider.from
        property alias to: slider.to
        property alias stepSize: slider.stepSize
        property real current
        signal moved(real value)
        Layout.fillWidth: true
        spacing: Theme.sm
        Text { Layout.preferredWidth: 88; text: line.text; elide: Text.ElideRight; font { family: Theme.body; pixelSize: 13 } color: Theme.text }
        ValueSlider {
            id: slider
            Layout.fillWidth: true
            snapMode: T.Slider.SnapAlways
            Accessible.name: line.text
            onMoved: line.moved(value)
            Binding { target: slider; property: "value"; value: line.current; when: !slider.pressed }
        }
        Text { Layout.preferredWidth: 48; horizontalAlignment: Text.AlignRight; text: line.shown; font { family: Theme.mono; pixelSize: 11 } color: Theme.textMuted }
    }
    component Colors: RowLayout {
        id: swatches
        property string text
        property string current
        signal selected(string value)
        readonly property var colors: [
            { name: qsTr("White"), value: "#FFFFFF" }, { name: qsTr("Grey"), value: "#9E9E9E" }, { name: qsTr("Black"), value: "#000000" },
            { name: qsTr("Yellow"), value: "#FFEB3B" }, { name: qsTr("Orange"), value: "#FF9800" }, { name: qsTr("Red"), value: "#F44336" },
            { name: qsTr("Pink"), value: "#FF80AB" }, { name: qsTr("Purple"), value: "#B388FF" }, { name: qsTr("Blue"), value: "#2979FF" },
            { name: qsTr("Cyan"), value: "#00E5FF" }, { name: qsTr("Green"), value: "#69F0AE" }
        ]
        Layout.fillWidth: true
        spacing: 2
        Text { Layout.preferredWidth: 88; text: swatches.text; elide: Text.ElideRight; font { family: Theme.body; pixelSize: 13 } color: Theme.text }
        Repeater {
            model: swatches.colors
            T.AbstractButton {
                id: swatch
                required property var modelData
                readonly property bool chosen: swatches.current.toUpperCase() === modelData.value
                implicitWidth: 20; implicitHeight: 24
                focusPolicy: Qt.TabFocus
                Accessible.name: swatches.text + ": " + modelData.name
                Accessible.checkable: true
                Accessible.checked: chosen
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                contentItem: Item {
                    Rectangle {
                        anchors.centerIn: parent
                        width: 20; height: 20; radius: 10
                        color: "transparent"
                        border { width: 2; color: swatch.chosen || swatch.visualFocus ? Theme.accent : swatch.hovered ? Theme.outlineVariant : "transparent" }
                        Rectangle { anchors.centerIn: parent; width: 14; height: 14; radius: 7; color: swatch.modelData.value; border { width: 1; color: Theme.outlineVariant } }
                    }
                }
                onClicked: swatches.selected(modelData.value)
            }
        }
        Item { Layout.fillWidth: true }
    }

    Rectangle {
        id: stage
        Layout.fillWidth: true
        implicitHeight: 104
        radius: Theme.radius
        clip: true
        // Dark and bright, as a film may be.
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: "#15212B" }
            GradientStop { position: 0.5; color: "#4F7486" }
            GradientStop { position: 1; color: "#E8E2D0" }
        }
        /// Pixels for one step of outline or shadow, next to text of 32 pixels.
        readonly property real unit: 0.55
        component Sample: Text {
            anchors.centerIn: parent
            text: qsTr("This is how it looks")
            font { family: root.look.font || "Arial"; pixelSize: 32 * root.look.size; bold: root.look.bold }
        }
        Rectangle {
            anchors.centerIn: parent
            visible: root.look.backgroundOpacity > 0
            width: sample.implicitWidth + 12 * stage.unit
            height: sample.implicitHeight + 12 * stage.unit
            color: root.look.backgroundColor
            opacity: root.look.backgroundOpacity
        }
        // As one picture, so that see-through edges don't add up.
        Item {
            anchors.fill: parent
            opacity: root.look.opacity
            layer.enabled: opacity < 1
            Sample {
                visible: root.look.shadow > 0 && root.look.backgroundOpacity === 0
                anchors { horizontalCenterOffset: root.look.shadow * stage.unit; verticalCenterOffset: root.look.shadow * stage.unit }
                color: "#BF000000"
            }
            Repeater {
                model: root.look.outline > 0 ? 16 : 0
                Sample {
                    required property int index
                    anchors {
                        horizontalCenterOffset: Math.cos(index * Math.PI / 8) * root.look.outline * stage.unit
                        verticalCenterOffset: Math.sin(index * Math.PI / 8) * root.look.outline * stage.unit
                    }
                    color: root.look.outlineColor
                }
            }
            Sample { id: sample; color: root.look.color }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.xl
        uniformCellSizes: true
        ColumnLayout {
            Layout.alignment: Qt.AlignTop
            spacing: Theme.xs
            Heading { text: qsTr("Text") }
            RowLayout {
                spacing: Theme.sm
                Text { Layout.preferredWidth: 88; text: qsTr("Font"); font { family: Theme.body; pixelSize: 13 } color: Theme.text }
                OptionBox { Layout.fillWidth: true; options: root.look.fonts; current: root.look.font; onSelected: value => root.look.font = value; Accessible.name: qsTr("Font") }
            }
            Value { text: qsTr("Size"); shown: root.percent(current); from: 0.5; to: 2; stepSize: 0.05; current: root.look.size; onMoved: value => root.look.size = value }
            Colors { text: qsTr("Color"); current: root.look.color; onSelected: value => root.look.color = value }
            Value { text: qsTr("Opacity"); shown: root.percent(current); from: 0.1; to: 1; stepSize: 0.05; current: root.look.opacity; onMoved: value => root.look.opacity = value }
            Toggle { Layout.fillWidth: true; text: qsTr("Bold"); checked: root.look.bold; onToggled: root.look.bold = checked }
        }
        ColumnLayout {
            Layout.alignment: Qt.AlignTop
            spacing: Theme.xs
            Heading { text: qsTr("Around the text") }
            Value { text: qsTr("Outline"); shown: current > 0 ? current.toFixed(1) : qsTr("Off"); from: 0; to: 8; stepSize: 0.5; current: root.look.outline; onMoved: value => root.look.outline = value }
            Colors { enabled: root.look.outline > 0; opacity: enabled ? 1 : 0.4; text: qsTr("Color"); current: root.look.outlineColor; onSelected: value => root.look.outlineColor = value }
            Value { enabled: root.look.backgroundOpacity === 0; opacity: enabled ? 1 : 0.4; text: qsTr("Shadow"); shown: current > 0 ? current.toFixed(1) : qsTr("Off"); from: 0; to: 8; stepSize: 0.5; current: root.look.shadow; onMoved: value => root.look.shadow = value }
            Value { text: qsTr("Background"); shown: current > 0 ? root.percent(current) : qsTr("Off"); from: 0; to: 1; stepSize: 0.05; current: root.look.backgroundOpacity; onMoved: value => root.look.backgroundOpacity = value }
            Colors { enabled: root.look.backgroundOpacity > 0; opacity: enabled ? 1 : 0.4; text: qsTr("Color"); current: root.look.backgroundColor; onSelected: value => root.look.backgroundColor = value }
            Value { text: qsTr("Higher up"); shown: root.percent(current); from: 0; to: 0.9; stepSize: 0.05; current: root.look.raised; onMoved: value => root.look.raised = value }
        }
    }
    Toggle { Layout.fillWidth: true; text: qsTr("Use this for all subtitles"); checked: root.look.always; onToggled: root.look.always = checked }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: qsTr("Some anime subtitles bring their own look and keep it otherwise. Changing it can misplace translated signs.")
        font { family: Theme.body; pixelSize: 13 }
        color: Theme.textMuted
    }
    Row {
        Layout.alignment: Qt.AlignRight
        spacing: Theme.sm
        ActionButton { large: true; enabled: !root.look.isDefault; text: qsTr("Back to Normal"); icon.name: "restart_alt"; onClicked: root.look.reset() }
        ActionButton { large: true; primary: true; text: qsTr("Close"); onClicked: root.close() }
    }
}
