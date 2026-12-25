pragma ComponentBehavior: Bound
import QtQuick

// How subtitles look, with an example that follows every change.
Sheet {
    id: root
    required property var look
    title: qsTr("How subtitles look")
    contentSpacing: 14

    function percent(value: real): string { return Math.round(value * 100) + " %"; }

    FontLoader { id: sampleFont; source: root.look.fonts.find(font => font.value === root.look.font)?.file ?? "" }

    fixed: Rectangle {
        id: stage
        width: parent?.width ?? 0
        height: 96
        radius: Style.radius
        clip: true
        // Dark and bright, as a film may be.
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: "#15212B" }
            GradientStop { position: 0.5; color: "#4F7486" }
            GradientStop { position: 1; color: "#E8E2D0" }
        }
        /// mpv counts in 720ths of the height; a phone held sideways has about half as many points.
        readonly property real unit: 0.52
        component Sample: Text {
            anchors.centerIn: parent
            text: qsTr("This is how it looks")
            font { family: sampleFont.name; pixelSize: 47 * stage.unit * root.look.size; bold: root.look.bold }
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

    AppText { text: qsTr("Text"); color: Style.accent }
    ValueSlider { text: qsTr("Size"); shown: root.percent(current); from: 0.5; to: 2; stepSize: 0.05; current: root.look.size; onMoved: value => root.look.size = value }
    ColorRow { text: qsTr("Color"); current: root.look.color; onSelected: value => root.look.color = value }
    ValueSlider { text: qsTr("Opacity"); shown: root.percent(current); from: 0.1; to: 1; stepSize: 0.05; current: root.look.opacity; onMoved: value => root.look.opacity = value }
    Toggle { width: parent.width; text: qsTr("Bold"); checked: root.look.bold; onToggled: root.look.bold = checked }
    AppText { text: qsTr("Font") }
    ChoiceList { options: root.look.fonts; current: root.look.font; onSelected: value => root.look.font = value }

    AppText { text: qsTr("Outline and shadow"); color: Style.accent }
    ValueSlider { text: qsTr("Outline"); shown: current > 0 ? current.toFixed(1) : qsTr("Off"); from: 0; to: 8; stepSize: 0.5; current: root.look.outline; onMoved: value => root.look.outline = value }
    ColorRow { visible: root.look.outline > 0; text: qsTr("Outline color"); current: root.look.outlineColor; onSelected: value => root.look.outlineColor = value }
    ValueSlider { visible: root.look.backgroundOpacity === 0; text: qsTr("Shadow"); shown: current > 0 ? current.toFixed(1) : qsTr("Off"); from: 0; to: 8; stepSize: 0.5; current: root.look.shadow; onMoved: value => root.look.shadow = value }

    AppText { text: qsTr("Background"); color: Style.accent }
    ValueSlider { text: qsTr("Opacity"); shown: current > 0 ? root.percent(current) : qsTr("Off"); from: 0; to: 1; stepSize: 0.05; current: root.look.backgroundOpacity; onMoved: value => root.look.backgroundOpacity = value }
    ColorRow { visible: root.look.backgroundOpacity > 0; text: qsTr("Background color"); current: root.look.backgroundColor; onSelected: value => root.look.backgroundColor = value }

    AppText { text: qsTr("Position"); color: Style.accent }
    ValueSlider { text: qsTr("Higher up"); shown: root.percent(current); from: 0; to: 0.9; stepSize: 0.05; current: root.look.raised; onMoved: value => root.look.raised = value }

    Toggle {
        width: parent.width
        text: qsTr("Use this for all subtitles")
        details: qsTr("Some anime subtitles bring their own look. Changing it can misplace translated signs.")
        checked: root.look.always
        onToggled: root.look.always = checked
    }
    BigButton { width: parent.width; enabled: !root.look.isDefault; symbol: "restart_alt"; text: qsTr("Back to normal"); onClicked: root.look.reset() }
}
