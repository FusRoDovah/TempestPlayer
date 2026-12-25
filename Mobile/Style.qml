pragma Singleton
import QtQuick

// The dark colours of the desktop player's Theme.qml, with sizes for fingers.
QtObject {
    readonly property color background: "#080F11"
    readonly property color surface: "#192122"
    readonly property color surfaceHigh: "#242B2D"
    readonly property color outline: "#3B494C"
    readonly property color text: "#DCE4E5"
    readonly property color textMuted: "#BAC9CC"
    readonly property color accent: "#00E5FF"
    readonly property color textOnAccent: "#00363D"
    readonly property color danger: "#F87171"
    readonly property int gap: 12
    readonly property int touch: 48
    readonly property int radius: 10
    readonly property string headline: headlineFont.name
    readonly property string body: bodyFont.name
    readonly property string icons: iconFont.name
    readonly property FontLoader headlineFont: FontLoader { source: "qrc:/tempest/Fonts/SpaceGrotesk.ttf" }
    readonly property FontLoader bodyFont: FontLoader { source: "qrc:/tempest/Fonts/Ubuntu-Regular.ttf" }
    readonly property FontLoader iconFont: FontLoader { source: "qrc:/tempest/Fonts/MaterialSymbolsOutlined.ttf" }

    /// The menu that is open, so that going back closes it first.
    property var openSheet: null

    function time(milliseconds: real): string {
        if (milliseconds < 0)
            return "--:--";
        const total = Math.floor(milliseconds / 1000);
        const pad = n => String(n).padStart(2, "0");
        const hours = Math.floor(total / 3600);
        return (hours > 0 ? hours + ":" : "") + pad(Math.floor(total / 60) % 60) + ":" + pad(total % 60);
    }
}
