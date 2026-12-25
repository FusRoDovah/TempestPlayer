import QtQuick

// Text in the app's font. Plain, because most of it comes from other people.
Text {
    property bool muted: false
    textFormat: Text.PlainText
    wrapMode: Text.Wrap
    font { family: Style.body; pixelSize: muted ? 14 : 16 }
    color: muted ? Style.textMuted : Style.text
}
