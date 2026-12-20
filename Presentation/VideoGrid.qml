import QtQuick
import QtQuick.Templates as T

// Cards of films or series in as many columns as fit. A delegate fills the
// cell except for the gap at its right and bottom.
GridView {
    id: root

    property int smallest: 260  ///< Width of a card.
    property real ratio: 9 / 16 ///< Height of a picture per width.
    readonly property int columns: Math.max(1, Math.floor(width / smallest))
    readonly property int cardWidth: cellWidth - Theme.md
    readonly property int cardHeight: cellHeight - Theme.md

    clip: true
    topMargin: Theme.sm
    bottomMargin: Theme.md
    cellWidth: Math.floor(width / columns)
    // Below the picture are two lines of text.
    cellHeight: Math.round((cellWidth - 3 * Theme.md) * ratio) + 39 + 4 * Theme.md
    boundsBehavior: Flickable.StopAtBounds
    T.ScrollBar.vertical: Scroller {}
}
