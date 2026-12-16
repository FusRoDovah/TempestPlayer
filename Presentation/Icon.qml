import QtQuick

// A Material Symbol, chosen by name such as "play_arrow".
Text {
    property string name
    property int size: 18
    property bool filled: false

    text: name
    font.family: Theme.icons
    font.pixelSize: size
    font.variableAxes: ({ "FILL": filled ? 1 : 0 })
    // Qt's default text renderer leaves holes where a filled icon's shapes overlap.
    renderType: Text.NativeRendering
    color: Theme.textMuted
    width: size
    height: size
    horizontalAlignment: Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
    Accessible.ignored: true
}
