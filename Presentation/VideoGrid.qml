import QtQuick
import QtQuick.Templates as T

// Cards of films or series in as many columns as fit. A delegate fills the
// cell except for the gap at its right and bottom.
GridView {
    id: root

    readonly property int columns: Math.max(1, Math.floor(width / 260))
    readonly property int cardWidth: cellWidth - Theme.md
    readonly property int cardHeight: cellHeight - Theme.md

    clip: true
    topMargin: Theme.sm
    bottomMargin: Theme.md
    cellWidth: Math.floor(width / columns)
    // The picture is 16:9; below it are two lines of text.
    cellHeight: Math.round((cellWidth - 3 * Theme.md) * 9 / 16) + 39 + 4 * Theme.md
    boundsBehavior: Flickable.StopAtBounds
    T.ScrollBar.vertical: Scroller {}
}
