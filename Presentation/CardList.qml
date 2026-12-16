import QtQuick
import QtQuick.Templates as T

// A vertical list of CardRow entries.
ListView {
    spacing: Theme.sm
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    T.ScrollBar.vertical: Scroller {}
    moveDisplaced: Transition { NumberAnimation { property: "y"; duration: Theme.stateChange } }
    removeDisplaced: Transition { NumberAnimation { property: "y"; duration: Theme.stateChange } }
}
