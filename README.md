# TempestPlayer

A local-first music and video player for Windows 10 and 11. It plays music and video files, lists the music in your folders by artist, album, genre and track, and has a play queue, playlists, favorites, a history and statistics. Click an artist anywhere to see all of their music. *Edit Tags...* in the menu of a track or album corrects titles, artists and covers in the music files themselves. Albums play without gaps, and the media keys on your keyboard work. The *Now Playing* screen shows lyrics that follow the music, from an `.lrc` file next to the song, from the song's tags or, if you switch that on, from lrclib.net; Korean and Japanese kana can have their reading in Latin letters below. There is a ten-band equalizer, and you can choose the output device. Videos get their own library, continue where you stopped, and let you choose audio tracks and subtitles. *How Subtitles Look* in the settings and beside a playing video changes their font, size, colors, outline, shadow, background and height. You can change the shape of the picture or crop it, step through single pictures, and save one as a PNG. It also plays web streams, internet radio and YouTube links, shows chapters, and can show on Discord what you play, for series with the episode and for known anime with the cover from AniList. By default this appears as "Playing TempestPlayer", which Discord also shows next to your name in voice channels; the settings can switch it back to "Listening to" and "Watching". Playlists downloaded with TempestDL appear by themselves. Press F1 for the keyboard shortcuts.

## Download

Get the ZIP from the *Releases* page, unpack it and start `TempestPlayer.exe`. Keep the whole folder together. YouTube links need Microsoft's WebView2, which Windows 11 includes.

For Android, get the APK from the same page. The phone app plays films and series from Stremio addons and Mangayomi extensions, and the music and videos on the phone; see [Mobile/README.md](Mobile/README.md).

The design and roadmap are in [docs/PLAN.md](docs/PLAN.md).

## Building

You need:

- Visual Studio 2022 or its Build Tools, with the C++ workload and CMake
- [vcpkg](https://github.com/microsoft/vcpkg)
- Qt 6.12 or newer for MSVC 2022 x64, with the Qt WebView and Qt Image Formats modules; `tools\install-qt.ps1` downloads just what is needed

Set two environment variables:

- `VCPKG_ROOT`: your vcpkg folder
- `QT_ROOT_DIR`: your Qt kit folder, for example `C:\Qt\6.12.1\msvc2022_64`

Then, from a Visual Studio developer prompt:

```
cmake --preset windows
cmake --build --preset debug
ctest --preset debug
```

To run from the build folder, add `%QT_ROOT_DIR%\bin` to `PATH`. Use `--data-folder <folder>` to keep test data away from your own library.

## Packaging

`tools\package.ps1` puts a `RelWithDebInfo` build and everything it needs into `dist\TempestPlayer`. With `-Zip` it also writes the ZIP for a release.

## Releasing

Raise the version in `CMakeLists.txt` and `vcpkg.json`, describe it in a new first section of `CHANGELOG.md`, and push a tag like `v1.2.0`. GitHub then builds TempestPlayer, runs the tests and publishes the release, see `.github/workflows/release.yml`. To only try the build, start *Release* by hand on the *Actions* page.

## Films and series

The *Videos* page sorts your videos by what their names say. This needs no internet, and no file is changed.

- **Series:** `Show S01E02 - Title.mkv`, `Show 1x02.mkv`, `[Group] Show - 02.mkv` or `Show/Season 1/02 - Title.mkv`. A folder named `Specials` holds the specials.
- **Films:** `Metropolis (1927).mkv`, or a video in a folder named `Films` or `Movies`.
- Everything else is under *Other*, and *Folders* always lists all videos.

When an episode ends, the next one follows, also across seasons.

### Anime

The *Anime* page can show which of your series are anime, with covers, descriptions and the number of episodes from [AniList](https://anilist.co). This is off until you switch it on, there or in the settings. The title of every series in your video library is then sent to anilist.co; file names and folders are not. Answers and covers are kept on your computer, and no account is needed for this.

Only titles that are the same count as a match. If one is wrong or missing, open the series and choose *Wrong Anime?* or *Find Anime...*.

The titles can be shown in English, also where the files use the Japanese ones. If you connect your AniList account in the settings, finished episodes are added to your list, and episodes that your list counts as watched are marked in the library. Progress is never taken back on either side. You can also set the status of any anime, such as *Watching* or *Planned*: use *Set a Status...* on the *Anime* page, or *AniList Status...* at a title in *Browse Online*, where films and series from Stremio addons that are no anime do not have it. Episodes streamed from a plugin count as well once 90% was played, if the plugin numbers them and the title is known to AniList. If it is not, set its status at the title once, and the app remembers which anime you chose. The sign-in stays in Windows Credential Manager.

### TempestTrack

If [TempestTrack](https://github.com/FusRoDovah/TempestTrack) (TempestWatch 1.5 or newer) is installed, *Sync with TempestTrack* in the settings shares what you watch with it. Episodes and films you finish, from your library or streamed from a plugin, are counted there, and what TempestTrack counts as watched is marked in your library. Progress is never taken back on either side. Videos under *Other* are not shared. Both apps only exchange small files in TempestTrack's data folder; nothing goes over the internet.

## TempestHome

For TempestHome, Player keeps `%APPDATA%\Tempest\activity\tempestplayer.json` up to date with what you played last and how far,
which Home shows on its dashboard. Web addresses are left out. The file stays on this computer; *Share with TempestHome* in the
settings switches it off and removes it, and clearing the history empties it. Player works the same without TempestHome.

## Tempest themes

*Use the Tempest theme* in the settings gives Player the colours, fonts, corners and borders of the theme that all Tempest apps
share, and its animated background art in place of the slimes (*Show the theme's background art* switches that off). The art
is rebuilt from the theme's checked drawing parts only and moves like in the other apps; it hides on the video page and
stands still while Player is not the active window. Themes come with Player; TempestHome can manage them, but is not needed.

## Spotify

With your own app from [developer.spotify.com](https://developer.spotify.com/dashboard) and Spotify Premium, the *Spotify* page shows your library and controls an open Spotify app. Spotify's rules do not allow players that also play other services, so Spotify could block your app's ID. To build without it, set `TEMPEST_WITH_SPOTIFY` to `OFF`.

## Plugins

The *Plugins* page lists the plugins that come with TempestPlayer, by kind (*Sources*, *Library*) and with a filter. Each can be switched on or off, and clicking a plugin opens it:

- **Mangayomi Sources** brings films and series from websites through Mangayomi extensions, and has a page of its own (see below).
- **Stremio Addons** brings films and series through Stremio addons, and has a page of its own (see below).
- **Continue Watching** keeps the series you stream through extensions and addons, so you can go on with the next episode.
- **Favorites** keeps any title of any extension or addon in one list.

Continue Watching and Favorites show their titles in *Browse Online* under *My Titles*. Switched off, a plugin adds nothing and hides what it shows, but keeps it for when you switch it on again: Mangayomi Sources keeps its repositories and installed extensions, Stremio Addons its addons.

## Mangayomi extensions

TempestPlayer can use video extensions made for [Mangayomi](https://github.com/kodjodevf/mangayomi). Open the *Mangayomi Sources* plugin on the *Plugins* page. Under *Repositories*, add the address of a repository (its anime index, a `.json` file) or choose such a file on your computer. *Extensions* at a repository lists what it offers, with a filter by name or language, and installs it. *Installed* lists your extensions: *Browse* opens one in *Browse Online*, *Options* shows its settings, and updates are offered there. *Write Your Own* opens an editor for an extension of your own. It starts from a short example; *Full template* in the box above the script shows every function, with series, subtitles and settings, explained in comments. Both work as they are.

*Options* at the bottom of the page filters what the repositories offer. Extensions marked 18+ are hidden until you switch on *Adult extensions*, also in *Browse Online*. Under *Languages*, choose the languages you want offered; extensions for all languages always are, and installed ones stay.

*Browse Online* in the sidebar shows the films and series of an installed extension, under *Browse*. Covers in the AVIF format are shown as well. *My Titles* there keeps what you found across all extensions. *Continue Watching* lists the series you played, newest first: open one to get the episode after the one you saw to the end, or the one you stopped in. A film leaves the list once seen. *Add to Favorites* on the page of a title keeps it under *Favorites*. Titles stay when their extension is removed and open again once it is installed.

No repository is included, and the ones you add are made by other people. Use only those that you trust, and whose videos you are allowed to watch.

- **Works:** extensions written in JavaScript, with search, episodes, settings, subtitles (also those an extension decodes itself), separate sound tracks and request headers. Subtitles in the language of Windows, or else in English, are shown from the start; after you choose others, those of that language are.
- **Does not work:** extensions written in Dart or for manga and novels, torrents, and extensions that need a hidden browser or Mangayomi's own readers for certain video hosts. The app says which function is missing.
- **Limits:** an extension cannot read your files or start programs, and it cannot reach devices in your home network unless you enter their address in its settings. It can contact any website.

[Plugins/Mangayomi](Plugins/Mangayomi) has an example for public domain films from the Internet Archive. To try it, run `python -m http.server 8123 --bind 127.0.0.1` in that folder and add `http://127.0.0.1:8123/index.json`.

When an episode ends, the next one starts after a countdown of five seconds, which you can cancel. This works for videos of the library and for episodes from extensions and addons, across seasons. For streamed episodes, TempestPlayer looks for the streams of the next episode and takes the one most like the last, such as the same addon, quality and release. *Previous video* and *Next video* under the picture do the same at any time, and the button *Play the next episode automatically* there switches the countdown off. If a stream breaks off before the last tenth of the episode, nothing follows.

**Cast.** *Cast* beside the streams of a title shows who plays or voices whom, with pictures. For anime, also from China and Korea, characters and voice actors come from [AniList](https://anilist.co), with a choice of the language; for other series, the actors come from [TVmaze](https://www.tvmaze.com) (CC BY-SA); for other films there are only a few names, from Stremio's Cinemeta. It is looked up only when you open it, and only the title or IMDb ID is sent. Titles without an IMDb ID, as from extensions, are found by their exact name, so the title that was found is shown above the list.

**Related titles.** *Related* beside the streams of an anime shows its sequels, films and side stories, and the manga or light novel it comes from. A click looks for the title in the source that is open. In the library, the page of an anime series shows them as well; those you have open right away. They come from [AniList](https://anilist.co). In the catalog they are looked up only when you open the tab. Films and series that are no anime have none.

## Stremio addons

TempestPlayer can use [Stremio](https://www.stremio.com) addons. Open the *Stremio Addons* plugin on the *Plugins* page and add an addon by the address of its manifest (`https://.../manifest.json`, or a `stremio://` link). The page offers Stremio's own Cinemeta (catalogs and details of films and series) and OpenSubtitles while they are not installed. Addons with catalogs appear in *Browse Online* next to the Mangayomi extensions, with search and episodes; *Browse* on the page opens one there. Details come from the addon that listed a title, else from the first that has them, else from Cinemeta for IMDb titles, as in Stremio. Stream addons answer per episode, so series need such details to show their episodes. An addon that cannot search leaves searching to the installed addons that can, or else to Cinemeta, for the types it has streams of. When you open an episode, every installed addon that has streams for it is asked, in the order they were added, and the subtitles of subtitle addons are added to each stream. Continue Watching and Favorites work as with extensions.

Addons that need setting up, such as for an account, have a *Configure* page on their website; set them up there and add the address it gives you. Such addresses can hold keys, so TempestPlayer shows and logs only the addon's host name. *Refresh* reads the manifests again.

**Torrents through a debrid service.** TempestPlayer does not download torrents, but a debrid service can do that for it. With [Torrentio](https://torrentio.strem.fun), for example: open its configure page, choose your service (such as TorBox, Real-Debrid or AllDebrid), enter your API key and add the manifest address it gives you. Torrentio then answers with links to the service, which play like any other stream; each shows the release and its size. Torrentio has no catalogs, so add Cinemeta for browsing and searching. The key is part of those links, so TempestPlayer logs only the host name of every address it plays.

- **Works:** catalogs (one of each type, with more pages where the addon allows), search, details, episodes, streams with request headers, and subtitles.
- **Does not work:** torrents, YouTube links and links that open a website, which addons sometimes give instead of a stream. Only addresses with `https://` are accepted, except for a server on this computer.

TempestPlayer's own plugin format is not ready yet. A source plugin template that runs with Node.js is in [Plugins/Templates/Source](Plugins/Templates/Source).
