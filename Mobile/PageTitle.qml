import QtQuick
import QtQuick.Layouts

// The line at the top of a page, with a button to go back if there is somewhere to go.
RowLayout {
    id: root
    property string text
    property bool canGoBack: false
    signal backRequested()
    height: 56
    Layout.preferredHeight: 56
    spacing: 4
    BigButton { visible: root.canGoBack; symbol: "arrow_back"; onClicked: root.backRequested(); Accessible.name: qsTr("Back") }
    AppText {
        Layout.fillWidth: true
        text: root.text
        wrapMode: Text.NoWrap
        elide: Text.ElideRight
        font { family: Style.headline; pixelSize: 24 }
    }
}
