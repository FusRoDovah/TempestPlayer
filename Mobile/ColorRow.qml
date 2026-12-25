pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// A name with colours to pick from.
Column {
    id: root
    property string text
    property string current
    signal selected(string value)
    readonly property var colors: [
        { name: qsTr("White"), value: "#FFFFFF" }, { name: qsTr("Grey"), value: "#9E9E9E" }, { name: qsTr("Black"), value: "#000000" },
        { name: qsTr("Yellow"), value: "#FFEB3B" }, { name: qsTr("Orange"), value: "#FF9800" }, { name: qsTr("Red"), value: "#F44336" },
        { name: qsTr("Pink"), value: "#FF80AB" }, { name: qsTr("Purple"), value: "#B388FF" }, { name: qsTr("Blue"), value: "#2979FF" },
        { name: qsTr("Cyan"), value: "#00E5FF" }, { name: qsTr("Green"), value: "#69F0AE" }
    ]
    width: parent?.width ?? 0
    AppText { text: root.text }
    Flow {
        width: parent.width
        Repeater {
            model: root.colors
            AbstractButton {
                id: swatch
                required property var modelData
                readonly property bool chosen: root.current.toUpperCase() === modelData.value
                width: Style.touch; height: Style.touch
                Accessible.name: modelData.name
                Accessible.checked: chosen
                contentItem: Item {
                    Rectangle {
                        anchors.centerIn: parent
                        width: swatch.chosen ? 40 : 32; height: width; radius: width / 2
                        color: "transparent"
                        border { width: swatch.chosen ? 2 : 0; color: Style.accent }
                        Rectangle { anchors.centerIn: parent; width: 30; height: 30; radius: 15; color: swatch.modelData.value; border { width: 1; color: Style.outline } }
                    }
                }
                onClicked: root.selected(modelData.value)
            }
        }
    }
}
