pragma ComponentBehavior: Bound
import QtQuick

// Hours played per day, month or year, stacked by source.
Item {
    id: root

    /// Objects with a label, a name and milliseconds for each series key.
    required property var bars
    /// Objects with a key, a name and a color, from the bottom up.
    required property var series
    property int hovered: -1

    readonly property real highest: Math.max(0, ...bars.map(bar => total(bar)))
    readonly property real step: {
        const minute = 60000;
        for (const minutes of [1, 5, 10, 15, 30, 60, 120, 180, 300, 600, 1200, 3000, 6000, 12000, 30000])
            if (highest <= 4 * minutes * minute)
                return minutes * minute;
        return Math.ceil(highest / 4 / 3600000) * 3600000;
    }
    readonly property int steps: Math.max(1, Math.ceil(highest / step))

    function total(bar: var): real { return series.reduce((sum, one) => sum + bar[one.key], 0); }
    function axisText(ms: real): string {
        return ms === 0 ? "0" : ms % 3600000 === 0 ? qsTr("%1 h").arg(ms / 3600000) : qsTr("%1 min").arg(ms / 60000);
    }

    Accessible.role: Accessible.Chart
    Accessible.name: qsTr("Time played, also available as a table")

    Item {
        id: plot
        anchors { fill: parent; leftMargin: 56; topMargin: 8; bottomMargin: 24 }

        Repeater {
            model: root.steps + 1
            Item {
                id: line
                required property int index
                width: plot.width
                y: plot.height * (1 - index / root.steps)
                Rectangle { width: parent.width; height: 1; color: line.index === 0 ? Theme.outline : Theme.surfaceHigh }
                Text {
                    anchors { right: parent.left; rightMargin: Theme.sm; verticalCenter: parent.top }
                    text: root.axisText(line.index * root.step)
                    font { family: Theme.mono; pixelSize: 11 }
                    color: Theme.textMuted
                }
            }
        }

        Repeater {
            id: columns
            model: root.bars
            Item {
                id: column
                required property int index
                required property var modelData
                readonly property real slot: plot.width / Math.max(1, columns.count)
                // Labels that would touch are left out, counted from the newest.
                readonly property int every: Math.ceil(40 / Math.max(1, slot))
                x: index * slot
                width: slot
                height: plot.height

                Rectangle {
                    anchors.fill: parent
                    visible: root.hovered === column.index
                    color: "#14FFFFFF"
                }
                Column {
                    id: stack
                    // The upper segments come first. Two pixels keep them apart.
                    readonly property var parts: root.series.filter(one => column.modelData[one.key] > 0).reverse()
                    anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter }
                    width: Math.min(24, Math.max(2, column.slot * 0.7))
                    spacing: 2
                    Repeater {
                        model: stack.parts
                        Rectangle {
                            required property int index
                            required property var modelData
                            readonly property real share: column.modelData[modelData.key] / (root.steps * root.step)
                            width: stack.width
                            height: Math.max(1, plot.height * share - (index < stack.parts.length - 1 ? 2 : 0))
                            topLeftRadius: index === 0 ? Math.min(4, width / 2, height) : 0
                            topRightRadius: topLeftRadius
                            color: modelData.color
                        }
                    }
                }
                Text {
                    anchors { top: parent.bottom; topMargin: 6; horizontalCenter: parent.horizontalCenter }
                    visible: (columns.count - 1 - column.index) % column.every === 0
                    text: column.modelData.label
                    font { family: Theme.mono; pixelSize: 11 }
                    color: Theme.textMuted
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.NoButton
            onPositionChanged: mouse => root.hovered = Math.max(0, Math.min(root.bars.length - 1, Math.floor(mouse.x / width * root.bars.length)))
            onExited: root.hovered = -1
        }

        Rectangle {
            id: tip
            readonly property var bar: root.hovered >= 0 && root.hovered < root.bars.length ? root.bars[root.hovered] : null
            readonly property real center: (root.hovered + 0.5) * plot.width / Math.max(1, root.bars.length)
            visible: bar !== null
            x: center + width + 24 > plot.width ? center - width - 16 : center + 16
            width: tipText.width + 2 * Theme.md
            height: tipText.height + 2 * Theme.sm
            radius: Theme.radius
            color: Theme.surfaceHigh
            border.width: Theme.borderWidth
            border.color: Theme.outline
            Column {
                id: tipText
                x: Theme.md; y: Theme.sm
                spacing: Theme.xs
                Text {
                    text: tip.bar ? tip.bar.name : ""
                    font { family: Theme.body; pixelSize: 12; weight: Font.Medium }
                    color: Theme.text
                }
                Repeater {
                    model: root.series
                    Row {
                        id: entry
                        required property var modelData
                        spacing: Theme.sm
                        Rectangle { anchors.verticalCenter: parent.verticalCenter; width: 8; height: 8; radius: 2; color: entry.modelData.color }
                        Text {
                            text: entry.modelData.name + "  " + Theme.formatDuration(tip.bar ? tip.bar[entry.modelData.key] : 0)
                            font { family: Theme.mono; pixelSize: 11 }
                            color: Theme.textMuted
                        }
                    }
                }
            }
        }
    }
}
