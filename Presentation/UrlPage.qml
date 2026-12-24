import QtQuick
import QtQuick.Layouts

Item {
    id: root

    required property StreamController streams
    property bool invalid: false

    function focusAddress(): void {
        address.forceActiveFocus();
        address.selectAll();
    }
    function play(): void {
        invalid = !streams.open(address.text);
    }

    PageHeader {
        id: header
        width: parent.width
        title: qsTr("Open Media URL")
    }

    Column {
        anchors { left: parent.left; right: parent.right; top: header.bottom; margins: Theme.lg }
        spacing: Theme.lg

        Rectangle {
            width: Math.min(parent.width, 896)
            height: content.height + 2 * Theme.lg
            radius: Theme.radiusLarge
            color: Theme.surface
            border.width: Theme.borderWidth
            border.color: Theme.outlineVariant

            Column {
                id: content
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.lg }
                spacing: Theme.md

                Text {
                    text: qsTr("Stream, Media or YouTube URL")
                    font { family: Theme.body; pixelSize: 14; weight: Font.Medium }
                    color: Theme.text
                }
                RowLayout {
                    width: parent.width
                    spacing: Theme.sm
                    SearchField {
                        id: address
                        Layout.fillWidth: true
                        implicitHeight: 40
                        iconName: "link"
                        font { family: Theme.mono; pixelSize: 13 }
                        inputMethodHints: Qt.ImhUrlCharactersOnly
                        placeholderText: "https://"
                        Accessible.name: qsTr("Address")
                        onTextChanged: root.invalid = false
                        onAccepted: root.play()
                    }
                    ActionButton {
                        large: true
                        highlighted: true
                        enabled: address.text.trim() !== ""
                        text: qsTr("Play")
                        icon.name: "play_arrow"
                        onClicked: root.play()
                    }
                }
                Text {
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: root.invalid ? qsTr("This is not a web address. It should look like https://example.com/video.m3u8")
                                       : qsTr("Plays links to music and video files, HLS and DASH streams, internet radio and YouTube videos.")
                    font { family: Theme.body; pixelSize: 13 }
                    color: root.invalid ? Theme.danger : Theme.textMuted
                }

                Column {
                    visible: root.streams.buffering
                    width: parent.width
                    spacing: Theme.xs
                    Item {
                        width: parent.width
                        height: 16
                        Text {
                            text: qsTr("Buffering...")
                            font { family: Theme.mono; pixelSize: 12 }
                            color: Theme.accent
                        }
                        Text {
                            anchors.right: parent.right
                            text: [root.streams.bufferPercent + " %", root.streams.downloadSpeed].filter(part => part !== "").join(" · ")
                            font { family: Theme.mono; pixelSize: 12 }
                            color: Theme.text
                        }
                    }
                    ProgressLine { width: parent.width; value: root.streams.bufferPercent / 100 }
                }

                GridLayout {
                    visible: root.streams.active
                    width: parent.width
                    columns: width < 640 ? 2 : 4
                    columnSpacing: Theme.sm
                    rowSpacing: Theme.sm
                    uniformCellWidths: true
                    Repeater {
                        model: root.streams.details
                        Rectangle {
                            id: detail
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: 52
                            radius: Theme.radius
                            color: Theme.surfaceLowest
                            border.width: Theme.borderWidth
                            border.color: Theme.outlineVariant
                            Column {
                                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Theme.sm }
                                spacing: 2
                                Text {
                                    text: detail.modelData.label
                                    font { family: Theme.mono; pixelSize: 11 }
                                    color: Theme.textMuted
                                }
                                Text {
                                    width: parent.width
                                    text: detail.modelData.value
                                    elide: Text.ElideRight
                                    font { family: Theme.mono; pixelSize: 12 }
                                    color: Theme.text
                                }
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            visible: root.streams.failedAddress !== ""
            width: Math.min(parent.width, 896)
            height: failure.height + 2 * Theme.md
            radius: Theme.radiusLarge
            color: Theme.surface
            border.width: Theme.borderWidth
            border.color: Theme.danger

            RowLayout {
                id: failure
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Theme.md }
                spacing: Theme.md
                Icon { name: "error"; size: 22; color: Theme.danger }
                Column {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        width: parent.width
                        text: root.streams.failedReason
                        wrapMode: Text.Wrap
                        font { family: Theme.headline; pixelSize: 15; variableAxes: ({ "wght": 600 }) }
                        color: Theme.danger
                        Accessible.role: Accessible.AlertMessage
                    }
                    Text {
                        width: parent.width
                        text: root.streams.failedAddress
                        elide: Text.ElideMiddle
                        font { family: Theme.mono; pixelSize: 12 }
                        color: Theme.textMuted
                    }
                }
                ActionButton {
                    // Some owners allow their videos only on YouTube's website.
                    visible: /^https:\/\/(www\.|m\.|music\.)?(youtube\.com|youtu\.be)\//.test(root.streams.failedAddress)
                    text: qsTr("Open on YouTube")
                    icon.name: "open_in_new"
                    onClicked: Qt.openUrlExternally(root.streams.failedAddress)
                }
                ActionButton { text: qsTr("Retry"); icon.name: "refresh"; onClicked: root.streams.retry() }
            }
        }
    }
}
