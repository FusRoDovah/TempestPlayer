import QtQuick
import QtQuick.Layouts

// The bar at the top of a page. Its children are placed on the right.
Rectangle {
    id: root

    property alias icon: icon.name
    property alias title: title.text
    property alias details: details.text
    property bool canGoBack: false
    default property alias actions: actionRow.data
    signal backRequested()

    implicitHeight: 64
    color: Theme.surfaceLowest
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: Theme.borderWidth; color: Theme.outlineVariant }

    RowLayout {
        anchors { fill: parent; leftMargin: Theme.lg; rightMargin: Theme.lg }
        spacing: Theme.sm
        IconButton {
            visible: root.canGoBack
            label: qsTr("Back")
            icon.name: "arrow_back"
            iconSize: 20
            onClicked: root.backRequested()
        }
        Icon { id: icon; visible: name !== ""; size: 24; color: Theme.accent }
        Text {
            id: title
            textFormat: Text.PlainText
            Layout.fillWidth: !details.visible
            elide: Text.ElideRight
            font { family: Theme.headline; pixelSize: 24; variableAxes: ({ "wght": 700 }); letterSpacing: -0.25 }
            color: Theme.text
        }
        Text {
            id: details
            visible: text !== ""
            Layout.fillWidth: true
            elide: Text.ElideRight
            font { family: Theme.mono; pixelSize: 11 }
            color: Theme.textMuted
        }
        Row { id: actionRow; spacing: Theme.sm }
    }
}
