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
    required property AnimeSyncController animeSync
    required property WatchSyncController watchSync
    required property HomeShareController homeShare
    signal addFolderRequested()
    signal shortcutsRequested()
    signal subtitleStyleRequested()

    /// Scrolls to the part about anime.
    function showAnime(): void {
        view.contentY = Math.min(animeBox.y + column.y - Theme.lg, view.contentHeight - view.height);
    }

    Flickable {
        id: view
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
                border.width: Theme.borderWidth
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
                                border.width: Theme.borderWidth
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
                border.width: Theme.borderWidth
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
                height: subtitles.implicitHeight + 2 * Theme.lg
                radius: Theme.radiusLarge
                color: Theme.surface
                border.width: Theme.borderWidth
                border.color: Theme.outlineVariant

                ColumnLayout {
                    id: subtitles
                    x: Theme.lg; y: Theme.lg
                    width: parent.width - 2 * Theme.lg
                    spacing: Theme.md

                    Text {
                        text: qsTr("Subtitles")
                        font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                        color: Theme.text
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: qsTr("Font, size, colors, outline, background and height. While a video plays, the button is also next to its subtitles.")
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.textMuted
                    }
                    ActionButton { large: true; text: qsTr("How Subtitles Look..."); icon.name: "format_size"; onClicked: root.subtitleStyleRequested() }
                }
            }

            Rectangle {
                width: parent.width
                height: discord.implicitHeight + 2 * Theme.lg
                radius: Theme.radiusLarge
                color: Theme.surface
                border.width: Theme.borderWidth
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
                        enabled: root.presence.enabled
                        text: qsTr("Also show it next to my name in voice channels, as \"Playing TempestPlayer\"")
                        checked: root.presence.asGame
                        onToggled: root.presence.asGame = checked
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
                border.width: Theme.borderWidth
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
                objectName: "lookCard"
                width: parent.width
                height: lookCard.implicitHeight + 2 * Theme.lg
                radius: Theme.radiusLarge
                color: Theme.surface
                border.width: Theme.borderWidth
                border.color: Theme.outlineVariant

                ColumnLayout {
                    id: lookCard
                    x: Theme.lg; y: Theme.lg
                    width: parent.width - 2 * Theme.lg
                    spacing: Theme.sm

                    Text {
                        text: qsTr("Look")
                        font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                        color: Theme.text
                    }
                    Toggle {
                        Layout.fillWidth: true
                        text: qsTr("Use the Tempest theme")
                        checked: TempestLook.tempest
                        onToggled: TempestLook.tempest = checked
                    }
                    Toggle {
                        Layout.fillWidth: true
                        visible: TempestLook.tempest
                        text: qsTr("Show the theme's background art")
                        checked: TempestLook.art
                        onToggled: TempestLook.art = checked
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        visible: TempestLook.tempest
                        spacing: Theme.md

                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Theme for TempestPlayer")
                            font { family: Theme.body; pixelSize: 14 }
                            color: Theme.text
                        }
                        SelectBox {
                            Accessible.name: qsTr("Theme for TempestPlayer")
                            implicitWidth: 260
                            enabled: !TempestLook.fixed
                            textRole: "name"
                            valueRole: "id"
                            model: [{ id: "", name: qsTr("Global theme (%1)").arg(TempestLook.globalName) }].concat(TempestLook.themes)
                            currentIndex: Math.max(0, indexOfValue(TempestLook.own))
                            onActivated: TempestLook.choose(currentValue)
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: TempestLook.fixed && TempestLook.tempest
                            ? qsTr("TempestHome is set to give every Tempest app the same theme, so a choice here waits until that changes.")
                            : qsTr("Colours, fonts, corners, borders and background art of the theme that all Tempest apps share. TempestHome can manage the themes, but is not needed.")
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.textMuted
                    }
                }
            }

            Rectangle {
                objectName: "watchSyncCard"
                visible: root.watchSync.available || root.watchSync.enabled
                width: parent.width
                height: visible ? watchCard.implicitHeight + 2 * Theme.lg : 0
                radius: Theme.radiusLarge
                color: Theme.surface
                border.width: Theme.borderWidth
                border.color: Theme.outlineVariant

                ColumnLayout {
                    id: watchCard
                    x: Theme.lg; y: Theme.lg
                    width: parent.width - 2 * Theme.lg
                    spacing: Theme.sm

                    Text {
                        text: qsTr("TempestTrack")
                        font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                        color: Theme.text
                    }
                    Toggle {
                        Layout.fillWidth: true
                        enabled: root.watchSync.available || root.watchSync.enabled
                        text: qsTr("Sync with TempestTrack")
                        checked: root.watchSync.enabled
                        onToggled: root.watchSync.enabled = checked
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: root.watchSync.available
                            ? qsTr("Episodes and films you finish here, also streamed ones, are counted in TempestTrack, and what TempestTrack counts as watched is marked here. The first time, this includes everything you already watched. TempestTrack adds a title to its library by itself only when exactly one title of that name is found, and asks about the rest. Progress is never taken back on either side.")
                            : qsTr("TempestTrack is not installed on this computer any more.")
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.textMuted
                    }
                }
            }

            Rectangle {
                objectName: "homeShareCard"
                width: parent.width
                height: homeCard.implicitHeight + 2 * Theme.lg
                radius: Theme.radiusLarge
                color: Theme.surface
                border.width: Theme.borderWidth
                border.color: Theme.outlineVariant

                ColumnLayout {
                    id: homeCard
                    x: Theme.lg; y: Theme.lg
                    width: parent.width - 2 * Theme.lg
                    spacing: Theme.sm

                    Text {
                        text: qsTr("TempestHome")
                        font { family: Theme.headline; pixelSize: 18; variableAxes: ({ "wght": 600 }) }
                        color: Theme.text
                    }
                    Toggle {
                        Layout.fillWidth: true
                        text: qsTr("Share with TempestHome")
                        checked: root.homeShare.enabled
                        onToggled: root.homeShare.enabled = checked
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: qsTr("What you played last appears on the dashboard of TempestHome. The list stays on this computer, in the shared Tempest folder, and leaves out web addresses. TempestPlayer works the same without TempestHome.")
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.textMuted
                    }
                }
            }

            Rectangle {
                id: animeBox
                width: parent.width
                height: animeCard.implicitHeight + 2 * Theme.lg
                radius: Theme.radiusLarge
                color: Theme.surface
                border.width: Theme.borderWidth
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
                        text: qsTr("Finds covers and descriptions. The title of every series in your video library is sent to anilist.co, also of those that are no anime, because only the answer tells. File names and folders are never sent. No account is needed for this.")
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.textMuted
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        enabled: root.anime.online
                        opacity: enabled ? 1 : 0.4
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Titles of anime")
                            font { family: Theme.body; pixelSize: 14 }
                            color: Theme.text
                        }
                        SelectBox {
                            Accessible.name: qsTr("Titles of anime")
                            implicitWidth: 220
                            textRole: "text"
                            // In the order of AnimeController.Titles.
                            model: [qsTr("As the files are named"), qsTr("English"), qsTr("Japanese in Latin letters"), qsTr("Japanese")].map(text => ({ text }))
                            currentIndex: root.anime.titles
                            onActivated: index => root.anime.titles = index
                        }
                    }
                    Rectangle { Layout.fillWidth: true; implicitHeight: Theme.borderWidth; color: Theme.outlineVariant }
                    Text {
                        Layout.fillWidth: true
                        text: root.animeSync.signedIn ? (root.animeSync.userName !== "" ? qsTr("Connected to AniList as %1").arg(root.animeSync.userName)
                                                                                        : qsTr("Connected to AniList"))
                                                      : qsTr("Sync with your AniList account")
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        font { family: Theme.body; pixelSize: 14; weight: Font.Medium }
                        color: Theme.text
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: qsTr("Episodes you finish here are added to your AniList, and episodes your list counts as watched are marked here. The first time, this includes everything you have already watched. Progress is never taken back on either side.")
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.textMuted
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: root.animeSync.needsClientId && !root.animeSync.signedIn
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        text: qsTr("1. Create an app at anilist.co/settings/developer; any name but \"AniList\" will do.\n"
                                   + "2. As its Redirect URL, enter: http://127.0.0.1:43822/callback\n"
                                   + "3. Enter the app's ID below. Never enter the secret.")
                        font { family: Theme.body; pixelSize: 13 }
                        lineHeight: 1.3
                        color: Theme.textMuted
                    }
                    SearchField {
                        id: aniListId
                        Layout.fillWidth: true
                        visible: root.animeSync.needsClientId && !root.animeSync.signedIn
                        iconName: "key"
                        placeholderText: qsTr("ID of your AniList app")
                        text: root.animeSync.clientId
                        validator: RegularExpressionValidator { regularExpression: /\d{0,12}/ }
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: text !== ""
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        text: root.animeSync.problem
                        font { family: Theme.body; pixelSize: 13 }
                        color: Theme.danger
                    }
                    Row {
                        spacing: Theme.sm
                        ActionButton {
                            visible: !root.animeSync.signedIn
                            large: true
                            highlighted: true
                            enabled: !root.animeSync.signingIn && (!aniListId.visible || aniListId.text !== "")
                            text: root.animeSync.signingIn ? qsTr("Waiting for the browser...") : qsTr("Log in with AniList")
                            icon.name: "login"
                            onClicked: {
                                if (aniListId.visible)
                                    root.animeSync.clientId = aniListId.text;
                                root.animeSync.signIn();
                            }
                        }
                        ActionButton {
                            visible: root.animeSync.signingIn
                            large: true
                            text: qsTr("Cancel")
                            onClicked: root.animeSync.cancelSignIn()
                        }
                        ActionButton {
                            visible: root.animeSync.signedIn
                            large: true
                            enabled: !root.animeSync.busy && root.anime.online
                            text: root.animeSync.busy ? qsTr("Syncing...") : qsTr("Sync Now")
                            icon.name: "sync"
                            onClicked: root.animeSync.syncNow()
                        }
                        ActionButton {
                            visible: root.animeSync.signedIn
                            large: true
                            text: qsTr("Disconnect")
                            icon.name: "logout"
                            onClicked: root.animeSync.signOut()
                        }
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
