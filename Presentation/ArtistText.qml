import QtQuick

// A line of text in which the names of artists become links under the mouse.
Text {
    id: root
    objectName: "artistText"

    /// The names as they appear in the text, in order.
    property var artists: []
    property string plain
    /// Outside the links; the text mostly lies on something clickable.
    property int restCursor: Qt.PointingHandCursor
    readonly property bool linked: hover.hovered && artists.length > 0

    function escaped(text: string): string {
        return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
    }
    function withLinks(): string {
        const lower = plain.toLowerCase();
        let html = "";
        let done = 0;
        for (let i = 0; i < artists.length; ++i) {
            const at = lower.indexOf(artists[i].toLowerCase(), done);
            if (at < 0 || artists[i] === "")
                continue;
            const end = at + artists[i].length;
            html += escaped(plain.slice(done, at)) + "<a href=\"" + i + "\">" + escaped(plain.slice(at, end)) + "</a>";
            done = end;
        }
        return html + escaped(plain.slice(done));
    }

    text: linked ? withLinks() : plain
    textFormat: linked ? Text.StyledText : Text.PlainText
    elide: Text.ElideRight
    font { family: Theme.body; pixelSize: 12 }
    color: Theme.textMuted
    linkColor: hoveredLink !== "" ? Theme.accent : color
    onLinkActivated: link => Links.artistRequested(artists[Number(link)])
    HoverHandler { id: hover; cursorShape: root.hoveredLink !== "" ? Qt.PointingHandCursor : root.restCursor }
}
