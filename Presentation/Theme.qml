pragma Singleton
import QtQuick

// Design tokens from the Stitch screens (dark theme). With the Tempest theme switched on, colours,
// roundness, border width and fonts come from the theme that every Tempest app shares (see TempestLook).
QtObject {
    readonly property bool tempest: TempestLook.tempest
    readonly property var look: TempestLook.colors

    readonly property color background: tempest ? look.background : "#080F11"
    readonly property color surfaceLowest: tempest ? look.surfaceLowest : "#080F11"
    readonly property color surface: tempest ? look.surface : "#192122"
    readonly property color surfaceHigh: tempest ? look.surfaceHigh : "#242B2D"
    readonly property color outline: tempest ? look.outline : "#849396"
    readonly property color outlineVariant: tempest ? look.outlineVariant : "#3B494C"
    readonly property color text: tempest ? look.text : "#DCE4E5"
    readonly property color textMuted: tempest ? look.textMuted : "#BAC9CC"
    readonly property color accent: tempest ? look.accent : "#00E5FF"
    readonly property color textOnAccent: tempest ? look.textOnAccent : "#00363D"
    readonly property color selected: tempest ? look.selected : "#11505A"
    readonly property color textOnSelected: tempest ? look.textOnSelected : "#D2F7FF"
    readonly property color success: tempest ? look.success : "#34D399"
    readonly property color warning: tempest ? look.warning : "#FEC931"
    readonly property color danger: tempest ? look.danger : "#F87171"
    readonly property color dangerSurface: tempest ? look.dangerSurface : "#3D93000A"
    readonly property color dangerOutline: tempest ? look.dangerOutline : "#80F87171"
    readonly property color errorContainer: tempest ? look.errorContainer : "#93000A"
    readonly property color textOnError: tempest ? look.textOnError : "#FFDAD6"

    readonly property int xs: 4
    readonly property int sm: 8
    readonly property int md: 16
    readonly property int lg: 24
    readonly property int xl: 32

    readonly property int radiusSmall: tempest ? Math.round(TempestLook.roundness * 0.75) : 6
    readonly property int radius: tempest ? TempestLook.roundness : 8
    readonly property int radiusLarge: tempest ? Math.round(TempestLook.roundness * 1.5) : 12
    readonly property int borderWidth: tempest ? TempestLook.borderWidth : 1

    readonly property int stateChange: 120
    readonly property int surfaceEnter: 240

    readonly property string headline: tempest && TempestLook.headingFamily ? TempestLook.headingFamily : headlineFont.name
    readonly property string body: tempest && TempestLook.bodyFamily ? TempestLook.bodyFamily : bodyFont.name
    readonly property string mono: monoFont.name
    readonly property string icons: iconFont.name

    readonly property FontLoader headlineFont: FontLoader { source: "Fonts/SpaceGrotesk.ttf" }
    readonly property FontLoader bodyFont: FontLoader { source: "Fonts/Ubuntu-Regular.ttf" }
    readonly property FontLoader bodyMediumFont: FontLoader { source: "Fonts/Ubuntu-Medium.ttf" }
    readonly property FontLoader monoFont: FontLoader { source: "Fonts/SpaceMono-Regular.ttf" }
    readonly property FontLoader monoBoldFont: FontLoader { source: "Fonts/SpaceMono-Bold.ttf" }
    readonly property FontLoader iconFont: FontLoader { source: "Fonts/MaterialSymbolsOutlined.ttf" }

    /// 11520000 becomes "3 h 12 min".
    function formatDuration(milliseconds: real): string {
        const minutes = Math.floor(milliseconds / 60000);
        if (minutes < 1)
            return milliseconds > 0 ? qsTr("under 1 min") : qsTr("0 min");
        const hours = Math.floor(minutes / 60);
        return hours === 0 ? qsTr("%1 min").arg(minutes) : qsTr("%1 h %2 min").arg(hours).arg(minutes % 60);
    }

    /// 83000 becomes "01:23"; unknown durations become "--:--".
    function formatTime(milliseconds: real): string {
        if (milliseconds < 0)
            return "--:--";
        const total = Math.floor(milliseconds / 1000);
        const pad = n => String(n).padStart(2, "0");
        const hours = Math.floor(total / 3600);
        const rest = pad(Math.floor(total / 60) % 60) + ":" + pad(total % 60);
        return hours > 0 ? hours + ":" + rest : rest;
    }
}
