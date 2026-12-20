pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

Item {
    id: root

    required property LibraryController library
    required property PlaybackController player
    required property AudioController audio
    required property PresenceController presence
    required property LyricsController lyrics
    required property AnimeController anime
    signal addFolderRequested()
    signal shortcutsRequested()

    Flickable {
        anchors.fill: parent
        contentHeight: column.height + 2 * Theme.lg
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}

        Column {
            id: column
            x: Theme.lg; y: Theme.lg
            width: Math.min(parent.width - 2 * Theme.lg, 720)
            spacing: Theme.lg

            Text {
                text: qsTr("Settings")
                font { family: Theme.headline; pixelSize: 24; variableAxes: ({ "wght": 700 }); letterSpacing: -0.25 }
                color: Theme.text
            }

            Rectangle {
                width: parent.width
                height: card.implicitHeight + 2 * Theme.lg
                radius: Theme.radiusLarge
                color: Theme.surface
                border.color: Theme.outlineVariant

                ColumnLayout {
                    id: card
                    x: Theme.lg; y: Theme.lg
                    width: parent.width - 2 * Theme.lg
                    spacing: Theme.md

                    Text {
                        text: qsTr("Library & Watched Folders")
                        font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                        color: Theme.text
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.xs
                        Repeater {
                            model: root.library.folders
                            Rectangle {
                                id: folder
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: 40
                                radius: Theme.radius
                                color: Theme.surfaceLowest
                                border.color: Theme.outlineVariant
                                RowLayout {
                                    anchors { fill: parent; leftMargin: Theme.sm; rightMargin: Theme.xs }
                                    spacing: Theme.sm
                                    Text {
                                        Layout.fillWidth: true
                                        text: folder.modelData.path
                                        elide: Text.ElideMiddle
                                        font { family: Theme.mono; pixelSize: 12 }
                                        color: Theme.text
                                    }
                                    Text {
                                        text: folder.modelData.available ? qsTr("Watched") : qsTr("Not available")
                                        font { family: Theme.mono; pixelSize: 12 }
                                        color: folder.modelData.available ? Theme.success : Theme.warning
                                    }
                                    IconButton {
                                        label: qsTr("Remove %1 from the library").arg(folder.modelData.path)
                                        icon.name: "close"
                                        onClicked: root.library.removeFolder(folder.modelData.id)
                                    }
                                }
                            }
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: qsTr("New music and videos in these folders appear by themselves. Removing a folder here never deletes your files.")
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.textMuted
                    }
                    RowLayout {
                        spacing: Theme.sm
                        ActionButton {
                            large: true
                            text: qsTr("Add Library Folder")
                            icon.name: "create_new_folder"
                            onClicked: root.addFolderRequested()
                        }
                        ActionButton {
                            large: true
                            enabled: !root.library.scanning && root.library.folders.length > 0
                            text: root.library.scanning ? qsTr("Scanning...") : qsTr("Scan Now")
                            icon.name: "refresh"
                            onClicked: root.library.rescan()
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: text !== ""
                        wrapMode: Text.Wrap
                        text: {
                            if (root.library.scanning)
                                return root.library.scanTotal > 0
                                    ? qsTr("%1 of %2 files").arg(root.library.scanDone).arg(root.library.scanTotal) : "";
                            const lines = [];
                            if (root.library.trackTotal > 0)
                                lines.push(qsTr("%1 tracks in your library.").arg(root.library.trackTotal));
                            if (root.library.unreadableFiles > 0)
                                lines.push(qsTr("%1 files are damaged or could not be read.").arg(root.library.unreadableFiles));
                            return lines.join(" ");
                        }
                        font { family: Theme.mono; pixelSize: 11 }
                        color: Theme.textMuted
                    }
                }
            }

            Rectangle {
                width: parent.width
                height: playback.implicitHeight + 2 * Theme.lg
                radius: Theme.radiusLarge
                color: Theme.surface
                border.color: Theme.outlineVariant

                ColumnLayout {
                    id: playback
                    x: Theme.lg; y: Theme.lg
                    width: parent.width - 2 * Theme.lg
                    spacing: Theme.md

                    Text {
                        text: qsTr("Audio")
                        font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                        color: Theme.text
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        uniformCellWidths: true
                        columnSpacing: Theme.md
                        rowSpacing: Theme.xs
                        Text {
                            text: qsTr("Audio Output Device")
                            font { family: Theme.body; pixelSize: 12 }
                            color: Theme.textMuted
                        }
                        Text {
                            text: qsTr("Equalizer Profile")
                            font { family: Theme.body; pixelSize: 12 }
                            color: Theme.textMuted
                        }
                        OptionBox {
                            Layout.fillWidth: true
                            options: root.audio.devices
                            current: root.audio.device
                            onSelected: value => root.audio.device = value
                            Accessible.name: qsTr("Audio output device")
                        }
                        OptionBox {
                            Layout.fillWidth: true
                            options: root.audio.profiles
                            current: root.audio.profile
                            onSelected: value => root.audio.profile = value
                            Accessible.name: qsTr("Equalizer profile")
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        uniformCellSizes: true
                        Repeater {
                            model: root.audio.frequencies
                            EqualizerBand {
                                required property int index
                                required property var modelData
                                Layout.fillWidth: true
                                frequency: modelData
                                gain: root.audio.gains[index]
                                limit: root.audio.gainLimit
                                onMoved: gain => root.audio.setGain(index, gain)
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.md
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Even out loudness (ReplayGain)")
                            elide: Text.ElideRight
                            font { family: Theme.body; pixelSize: 14 }
                            color: Theme.text
                        }
                        OptionBox {
                            implicitWidth: 224
                            options: [
                                { text: qsTr("Off"), value: PlaybackController.LoudnessOff },
                                { text: qsTr("Every track alike"), value: PlaybackController.LoudnessTrack },
                                { text: qsTr("Every album alike"), value: PlaybackController.LoudnessAlbum }
                            ]
                            current: root.player.loudness
                            onSelected: value => root.player.loudness = value
                            Accessible.name: qsTr("Even out loudness")
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: qsTr("Works for files that contain ReplayGain values. Per album, quiet tracks stay quieter than loud ones.")
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.textMuted
                    }
                }
            }

            Rectangle {
                width: parent.width
                height: discord.implicitHeight + 2 * Theme.lg
                radius: Theme.radiusLarge
                color: Theme.surface
                border.color: Theme.outlineVariant

                ColumnLayout {
                    id: discord
                    x: Theme.lg; y: Theme.lg
                    width: parent.width - 2 * Theme.lg
                    spacing: Theme.sm

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Discord")
                            font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                            color: Theme.text
                        }
                        Text {
                            visible: root.presence.enabled
                            text: root.presence.connected ? qsTr("Connected") : qsTr("Waiting for Discord...")
                            font { family: Theme.mono; pixelSize: 11 }
                            color: root.presence.connected ? Theme.success : Theme.textMuted
                        }
                    }
                    Toggle {
                        Layout.fillWidth: true
                        text: qsTr("Show what I play on Discord")
                        checked: root.presence.enabled
                        onToggled: root.presence.enabled = checked
                    }
                    Toggle {
                        Layout.fillWidth: true
                        enabled: root.presence.enabled
                        text: qsTr("Hide titles, only show \"Listening to music\" or \"Watching a video\"")
                        checked: root.presence.hideTitles
                        onToggled: root.presence.hideTitles = checked
                    }
                    Toggle {
                        Layout.fillWidth: true
                        enabled: root.presence.enabled && !root.presence.hideTitles
                        text: qsTr("Find album covers online")
                        checked: root.presence.findCovers
                        onToggled: root.presence.findCovers = checked
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: qsTr("Uses the Discord app on this computer; no login needed. File names, folders and your own pictures are never sent. To find a cover, the names of the artist, album and song are sent to Deezer and, if it does not know the song, to MusicBrainz.")
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.textMuted
                    }
                }
            }

            Rectangle {
                width: parent.width
                height: lyricsCard.implicitHeight + 2 * Theme.lg
                radius: Theme.radiusLarge
                color: Theme.surface
                border.color: Theme.outlineVariant

                ColumnLayout {
                    id: lyricsCard
                    x: Theme.lg; y: Theme.lg
                    width: parent.width - 2 * Theme.lg
                    spacing: Theme.md

                    Text {
                        text: qsTr("Lyrics")
                        font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                        color: Theme.text
                    }
                    Toggle {
                        Layout.fillWidth: true
                        text: qsTr("Look up missing lyrics online")
                        checked: root.lyrics.online
                        onToggled: root.lyrics.online = checked
                    }
                    Toggle {
                        Layout.fillWidth: true
                        text: qsTr("Show Korean and Japanese kana in Latin letters as well")
                        checked: root.lyrics.showReadings
                        onToggled: root.lyrics.showReadings = checked
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: qsTr("Lyrics are on the Now Playing screen. An .lrc file next to the song and lyrics inside the music file come first. To find others, the names of the artist, album and song and the song's length are sent to lrclib.net, only while you look at the lyrics.")
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.textMuted
                    }
                }
            }

            Rectangle {
                width: parent.width
                height: animeCard.implicitHeight + 2 * Theme.lg
                radius: Theme.radiusLarge
                color: Theme.surface
                border.color: Theme.outlineVariant

                ColumnLayout {
                    id: animeCard
                    x: Theme.lg; y: Theme.lg
                    width: parent.width - 2 * Theme.lg
                    spacing: Theme.md

                    Text {
                        text: qsTr("Anime")
                        font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                        color: Theme.text
                    }
                    Toggle {
                        Layout.fillWidth: true
                        text: qsTr("Look up anime at AniList")
                        checked: root.anime.online
                        onToggled: root.anime.online = checked
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: qsTr("Finds covers and descriptions. The title of every series in your video library is sent to anilist.co, also of those that are no anime, because only the answer tells. File names, folders and what you watch are never sent. No account is needed.")
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.textMuted
                    }
                }
            }

            ActionButton {
                large: true
                text: qsTr("Keyboard Shortcuts")
                icon.name: "keyboard"
                onClicked: root.shortcutsRequested()
            }
        }
    }
}
