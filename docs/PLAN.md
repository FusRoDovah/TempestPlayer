# TempestPlayer: pre-implementation plan

Status: **approved 16 December 2026**; Phases 1 and 2 are done except for automatic builds on GitHub (Phase 1, step 3). Answers section 20 of `TempestPlayer-spec-prompt.md`.

## 1. Dependency status

| Dependency | Current upstream | Plan | Notes |
|---|---|---|---|
| Qt | 6.12.1 LTS | Official MSVC 2022 x64 binaries | Last Qt version that supports Windows 10, which fits our target. vcpkg only has 6.11.2, so Qt stays outside vcpkg. Later LTS patches may be commercial-only. |
| Compiler | MSVC 2022 / 2026 | MSVC 2022 | Qt 6.12 documents 2022, not 2026, for x64. |
| libmpv | 0.42.0 (Nov 2026) | Pinned LGPL build, 0.42 or newer | Adds a Direct3D 11 render API. See section 2. |
| TagLib | 2.3.2 | 2.3.1 from vcpkg | LGPL-2.1 or MPL-1.1. |
| SQLite | 3.54.1 | 3.53.4 from vcpkg | Includes the WAL corruption fix from 3.53.3. FTS5 is needed for search. |
| QtKeychain | 0.17.0 | **Do not use** | The vcpkg port is at 0.14.3 and would pull in a second Qt. 0.17.0 cannot read secrets saved by older versions. A thin wrapper over Windows Credential Manager is small and the spec allows it. |
| Test framework | Catch2 3.16.1 | **Qt Test** | Ships with Qt and includes `QSignalSpy`, so there is one dependency fewer. |
| Discord Social SDK | 1.9 / 1.10 | Decide in Phase 10 | Presence works without login. The terms page refused automated access (HTTP 403), so **whether a media player may use the SDK is unconfirmed**. The guide tells games to use the Playing type. |
| AniList API | n/a | Lookup built in December 2026 | Public data only, no account. Docs still state the degraded limit of 30 requests/minute, so the app asks every 2.1 seconds. Terms: free for non-commercial use, no mass collection, not for a competing list or tracker service. List sync only adds to the user's own list at AniList, so it complements the service. |

vcpkg therefore supplies TagLib and SQLite, and since December 2026 also QuickJS-ng and lexbor for extensions (section 4.2). The MyAnimeList and Last.fm details were not re-checked; that happens before Phases 9 and 10.

### What is out of date in the spec

1. **Section 2.1, "the libmpv render API is OpenGL-based".** No longer true. mpv 0.42 added `render_d3d11.h`, which removes the main rendering conflict.
2. **Section 1, "design developed separately, minimal UI only".** Finished designs now exist, so this plan builds them in QML, screen by screen.

## 2. Playback backend: libmpv or GStreamer

The libmpv column was checked against the 0.42 source and an LGPL DLL. The GStreamer column is mostly from general knowledge and was not tested.

| | libmpv 0.42 | GStreamer 1.28 |
|---|---|---|
| ASS/SSA subtitles | libass built in | libass through the `assrender` element, wired up by us |
| Qt Quick on D3D11 | Renders to a D3D11 texture we supply; we write the Qt item | Ready-made `qml6d3d11sink` |
| Hardware decoding | d3d11va on Qt's own device | d3d11 decoders |
| Gapless, ReplayGain, speed, delays, frame step, screenshots | Built-in options and commands | Possible, but mostly our pipeline code |
| Equalizer | FFmpeg audio filters | Equalizer elements |
| Crossfade | Not native | Possible with a custom mixer pipeline |
| Windows packaging | One DLL, about 100 MB | Many DLLs plus plugin discovery |
| MSVC | Built with MinGW; we call its C API from MSVC | Official MSVC binaries |
| Licence | LGPL build available | LGPL core; plugins vary |

**Recommendation: libmpv.** GStreamer's main advantage here was native D3D11 output in Qt Quick, and libmpv now has that too. With GStreamer we would write and maintain much of what mpv already does.

### Rendering approach

1. Qt Quick keeps its default D3D11 backend.
2. A custom `MpvVideoItem` gets Qt's `ID3D11Device` and passes it to `mpv_render_context_create()`.
3. mpv renders into a texture we own, before Qt's main render pass, between `beginExternalCommands()` and `endExternalCommands()`.
4. Qt draws that texture like any other item, so QML controls can sit on top of the video.

KDE's MpvQt library cannot be used for this because it requires Qt's OpenGL backend.

**Fallback:** switch Qt to OpenGL and use mpv's older `render_gl.h`. Embedding a native mpv window is the last resort, because QML cannot reliably draw over it and the designs need overlays.

### Proposed answers to the other 2.1 questions

- **Crossfade:** defer until after the MVP. It needs a second mpv instance, and `IPlaybackEngine` will not rule that out.
- **Equalizer:** use FFmpeg filters through mpv.
- **Licence:** LGPL build only. It drops CD, DVD and D3D9 output, none of which the spec asks for.

## 3. Technical risks

| Risk | Response |
|---|---|
| **The D3D11 render API is about six weeks old.** mpv changes device state, and only one thread may use the device context at a time. | Prototype it first in Phase 2, with pass/fail criteria, before building on it. |
| **HDR.** The render API uses mpv's older `gpu` renderer, not `gpu-next`. | Expect HDR to be tone-mapped to SDR. HDR output is not promised. |
| **libmpv supply.** Suitable LGPL builds are third-party nightlies whose author does not guarantee the licensing. FFmpeg inside is LGPLv3. | Pin one build by SHA-256 for development. Before any public release, build libmpv ourselves and audit the configuration. |
| **libmpv packaging.** The prebuilt package omits `render_d3d11.h`, although the DLL contains the feature. It has no MSVC `.lib`. | Take the header from the matching mpv commit (permissive ISC licence) and generate the `.lib` during the build. |
| **LGPL duties.** | Ship Qt, libmpv and TagLib as replaceable DLLs, include licence texts, and maintain `THIRD_PARTY_LICENSES`. |
| **Windows folder watching can miss events.** | Treat watcher events as hints; a periodic scan is the source of truth. |
| **SMTC in an unpackaged app.** | Set an AppUserModelID and test on a clean Windows account. |
| **Designs load fonts and icons from the web.** | Bundle Space Grotesk, Ubuntu, Space Mono and Material Symbols, and record their licences. |

## 4. Repository layout and targets

The folder tree follows section 14 of the spec, plus `App/` (executable and wiring), `cmake/`, `docs/` and `third_party/`.

| CMake target | Folder | May depend on |
|---|---|---|
| `tempest_core` | `Core/` | Qt Core only |
| `tempest_application` | `Application/` | core |
| `tempest_database` | `Infrastructure/Database` | core, SQLite |
| `tempest_logging` | `Infrastructure/Logging` | core |
| `tempest_settings` | `Infrastructure/Settings` | core |
| `tempest_media_io` | `Infrastructure/Filesystem`, `Cache` | core, TagLib, Qt Gui (images) |
| `tempest_network` | `Infrastructure/Networking` | core, Qt Network |
| `tempest_platform_win` | `Infrastructure/Secrets` | core, Windows SDK |
| `tempest_media_controls_win` | `Infrastructure/Platform` | core, Windows SDK |
| `tempest_lyrics` | `Infrastructure/Lyrics` | core, Qt Network |
| `tempest_extensions` | `Infrastructure/Extensions` | core, Qt Network, QuickJS-ng, lexbor, Windows SDK |
| `tempest_images` | `Infrastructure/Images` | Qt Gui, libavif (a static Qt image plugin for AVIF) |
| `tempest_backend_mpv` | `Backends/Mpv` | core, libmpv |
| `tempest_backend_mpv_quick` | `Backends/Mpv/Quick` | backend_mpv, Qt Quick, D3D11 |
| `tempest_presentation` | `Presentation/` | core, application, Qt Quick |
| `tempest_player` (exe) | `App/` | everything; the only place parts are wired together |
| `tst_*` | `Tests/` | the target under test |

Later: `tempest_plugin_api` and `tempest_plugin_host` (section 4.1) and `tempest_integration_*`, which depend on core only.

Boundary rules:

- Core defines the interfaces (`IPlaybackEngine`, repositories, `ISecretStore`, `IMetadataReader`, `IMediaControls`, `IPowerManager`). Outer layers implement them.
- A configure-time check fails the build if a target links something outside this table.
- `IPlaybackEngine` uses plain types. No mpv property names appear outside `Backends/Mpv`.
- Database writes go through one writer thread. The UI thread never runs SQL or file scans.
- Logging uses Qt logging categories with a rotating JSON-lines file sink. Secrets are redacted and no logging library is added.

### 4.1 Runtime plugins

Proposed design, to be confirmed at the start of Phase 9:

- **Package:** a `.tplug` file is a ZIP with `manifest.json`, JavaScript code and assets.
- **Language:** JavaScript in Qt's own `QJSEngine`. Native DLL plugins would have full access to the PC and would have to match our exact Qt and compiler version. Scripts avoid both problems.
- **Access:** a plugin can only use functions the host gives it, such as HTTP to the hosts named in its manifest, its own storage, and returning metadata. There is no file system or process access.
- **Isolation:** plugins run off the UI thread with time limits. A plugin that keeps failing is disabled.
- **Types at first:** metadata, lyrics, tracking, source.
- **Sources:** a source plugin returns either `direct` media, played by libmpv, or an `embed`, shown in a web view with the site's own player. A template is in `Plugins/Templates/Source`. Sources must be official APIs or otherwise permitted.
- **YouTube (on hold, decided 16 December 2026):** not scheduled. When it resumes, Settings gets a YouTube section where users enter, test and remove their own API key. The key is kept in Windows Credential Manager, never in the settings file. Design so far: search through the YouTube Data API, playback in YouTube's embedded player. Each user needs their own API key, and Google's default limit is 100 searches a day. The equalizer, screenshots and other mpv features do not apply to embeds. This needs Qt WebView with Microsoft's WebView2, a **new dependency to approve** first. YouTube also requires a valid `Referer` header, so embedding needs a small prototype.
- **Repositories:** a URL to a JSON index listing versions and SHA-256 hashes. HTTPS only, hashes checked before install, and an update that asks for new permissions needs approval again.

### 4.2 Mangayomi extensions

Built in December 2026, ahead of Phase 9. The app runs JavaScript video extensions in Mangayomi's format. They are not `.tplug` packages, and their rules differ from section 4.1 because the format has no manifest of hosts and no hashes.

- **Parts:** `IExtensionHost` in core, `tempest_extensions` in `Infrastructure/Extensions`, `ExtensionController`, and the Plugins and Catalog pages.
- **Engine:** QuickJS-ng instead of `QJSEngine`, which has no `async` functions and no limit on memory. Lexbor reads the web pages.
- **Access:** HTTP and HTTPS only. Scripts have no file system or process access. Addresses in the home network are blocked, unless the host is the extension's own website or the user entered it in a setting.
- **Limits:** 256 MB of memory, 10 seconds of computing without a pause, 3 minutes for a request in total and 32 MB for each answer.
- **Repositories:** HTTPS only, except on this computer. None is included.
- **Not supported:** Dart, manga and novels, torrents, web view scripts, XPath and Mangayomi's readers for single video hosts.

### 4.3 Ideas for plugins

Collected on 20 December 2026, not scheduled yet.

1. **Update all:** one button, and a mark at *Plugins* when installed plugins have updates.
2. **Health check:** try each installed plugin in the background and mark those that stopped working.
3. **Search all plugins:** one search in the *Catalog* that asks every installed source at once.
4. **Continue watching:** the next episode of streamed series on the *Catalog* page. *Built in December 2026, under My Titles.*
5. **Favorites:** keep titles from any plugin in one list. *Built in December 2026, under My Titles.*
6. **Download an episode:** save a stream as a file to watch offline, where the source allows it.
7. **Subtitle files for streams:** add a local `.srt`, or search OpenSubtitles.
8. **What a plugin may do:** before installing, show which websites it contacts.
9. **Jellyfin or Plex as a source:** the user's own media server.
10. **AVIF pictures:** some sites send covers only as AVIF, which Qt cannot read without another image plugin. *Built in December 2026: a static Qt image plugin with libavif and dav1d in `Infrastructure/Images`.*

## 5. Initial database schema

Design choices:

- **One `entities` table** holds the UUID, timestamps, revision and soft-delete flag for every library object. Favorites, artwork, external IDs, history and positions can then use real foreign keys across all media types.
- IDs are UUIDv7 text. Times are UTC milliseconds.
- Files are separate from metadata, and one item can have several files. Paths and file hashes never sync.
- Search uses FTS5 with the trigram tokenizer because Japanese titles have no spaces. Queries under three characters fall back to `LIKE`.
- `sync_changes` is written in the same transaction as each user change. Until TempestSync exists it keeps only the newest row per entity and field group, so it does not grow forever.

**Recognising moved files:** match by size plus content hash, then by tags plus duration. If only the contents at a known path changed, it is the same item with edited tags. Ambiguous matches become new items and are never merged by guesswork.

### Migration 001: MVP

The file in `Infrastructure/Database/Migrations/` is authoritative; this is the original proposal.

```sql
CREATE TABLE entities (
  row         INTEGER PRIMARY KEY,   -- search_index.rowid; plain rowids can change on VACUUM
  id          TEXT NOT NULL UNIQUE,
  kind        TEXT NOT NULL CHECK (kind IN ('artist','album','genre','track','movie','video',
                'series','season','episode','stream','playlist')),
  created_at  INTEGER NOT NULL,
  updated_at  INTEGER NOT NULL,
  revision    INTEGER NOT NULL DEFAULT 1,
  deleted_at  INTEGER
) STRICT;
CREATE INDEX ix_entities_kind_created ON entities(kind, created_at DESC) WHERE deleted_at IS NULL;

-- Music
CREATE TABLE artists (
  id TEXT PRIMARY KEY REFERENCES entities(id) ON DELETE CASCADE,
  name TEXT NOT NULL, sort_name TEXT NOT NULL, match_key TEXT NOT NULL
) STRICT;
CREATE INDEX ix_artists_match ON artists(match_key);

CREATE TABLE albums (
  id TEXT PRIMARY KEY REFERENCES entities(id) ON DELETE CASCADE,
  title TEXT NOT NULL, sort_title TEXT NOT NULL, match_key TEXT NOT NULL,
  album_artist_id TEXT REFERENCES artists(id),
  release_date TEXT, is_compilation INTEGER NOT NULL DEFAULT 0
) STRICT;
CREATE INDEX ix_albums_match ON albums(match_key, album_artist_id);

CREATE TABLE genres (
  id TEXT PRIMARY KEY REFERENCES entities(id) ON DELETE CASCADE,
  name TEXT NOT NULL, match_key TEXT NOT NULL UNIQUE
) STRICT;

CREATE TABLE tracks (
  id TEXT PRIMARY KEY REFERENCES entities(id) ON DELETE CASCADE,
  title TEXT NOT NULL, sort_title TEXT NOT NULL,
  artist_text TEXT NOT NULL DEFAULT '',   -- all artists, as shown in lists
  album_id TEXT REFERENCES albums(id),
  disc_number INTEGER, track_number INTEGER, year INTEGER,
  duration_ms INTEGER,
  rg_track_gain REAL, rg_track_peak REAL, rg_album_gain REAL, rg_album_peak REAL
) STRICT;
CREATE INDEX ix_tracks_album ON tracks(album_id, disc_number, track_number);

CREATE TABLE track_artists (
  track_id TEXT NOT NULL REFERENCES tracks(id) ON DELETE CASCADE,
  artist_id TEXT NOT NULL REFERENCES artists(id),
  role TEXT NOT NULL DEFAULT 'performer', position INTEGER NOT NULL,
  PRIMARY KEY (track_id, role, position)
) STRICT;
CREATE INDEX ix_track_artists_artist ON track_artists(artist_id);

CREATE TABLE track_genres (
  track_id TEXT NOT NULL REFERENCES tracks(id) ON DELETE CASCADE,
  genre_id TEXT NOT NULL REFERENCES genres(id),
  PRIMARY KEY (track_id, genre_id)
) STRICT;
CREATE INDEX ix_track_genres_genre ON track_genres(genre_id);

-- Video: movies and other videos. Episodes arrive in a later migration.
CREATE TABLE videos (
  id TEXT PRIMARY KEY REFERENCES entities(id) ON DELETE CASCADE,
  title TEXT NOT NULL, sort_title TEXT NOT NULL,
  release_date TEXT, description TEXT, duration_ms INTEGER
) STRICT;

-- Files (local to this device)
CREATE TABLE library_folders (
  id TEXT PRIMARY KEY, path TEXT NOT NULL, path_key TEXT NOT NULL UNIQUE,
  media_hint TEXT NOT NULL DEFAULT 'auto', source TEXT NOT NULL DEFAULT 'user',
  watch INTEGER NOT NULL DEFAULT 1, last_scan_at INTEGER
) STRICT;

CREATE TABLE media_files (
  id TEXT PRIMARY KEY,
  entity_id TEXT NOT NULL REFERENCES entities(id) ON DELETE CASCADE,
  folder_id TEXT REFERENCES library_folders(id) ON DELETE SET NULL,
  path TEXT NOT NULL, path_key TEXT NOT NULL UNIQUE,
  size_bytes INTEGER NOT NULL, mtime_ms INTEGER NOT NULL,
  content_hash TEXT, hash_version INTEGER,
  container TEXT, audio_codec TEXT, video_codec TEXT,
  sample_rate INTEGER, bit_depth INTEGER, channels INTEGER, bitrate INTEGER,
  width INTEGER, height INTEGER,
  first_seen_at INTEGER NOT NULL, last_seen_at INTEGER NOT NULL,
  missing_since INTEGER, scan_error TEXT
) STRICT;
CREATE INDEX ix_files_entity ON media_files(entity_id);
CREATE INDEX ix_files_identity ON media_files(size_bytes, content_hash);
CREATE INDEX ix_files_missing ON media_files(missing_since) WHERE missing_since IS NOT NULL;

-- Artwork: the image files live in %LOCALAPPDATA%\TempestPlayer\artwork
CREATE TABLE artwork (
  id TEXT PRIMARY KEY, content_hash TEXT NOT NULL UNIQUE,
  cache_key TEXT NOT NULL, mime_type TEXT NOT NULL,
  width INTEGER, height INTEGER, source TEXT NOT NULL, source_url TEXT,
  created_at INTEGER NOT NULL
) STRICT;
CREATE TABLE entity_artwork (
  entity_id TEXT NOT NULL REFERENCES entities(id) ON DELETE CASCADE,
  role TEXT NOT NULL DEFAULT 'cover',
  artwork_id TEXT NOT NULL REFERENCES artwork(id),
  PRIMARY KEY (entity_id, role)
) STRICT;

-- User data
CREATE TABLE playlists (
  id TEXT PRIMARY KEY REFERENCES entities(id) ON DELETE CASCADE,
  name TEXT NOT NULL, description TEXT, sort_order INTEGER NOT NULL DEFAULT 0
) STRICT;
CREATE TABLE playlist_entries (
  id TEXT PRIMARY KEY,
  playlist_id TEXT NOT NULL REFERENCES playlists(id) ON DELETE CASCADE,
  entity_id TEXT NOT NULL REFERENCES entities(id),
  rank TEXT NOT NULL,              -- fractional rank: a move updates one row
  created_at INTEGER NOT NULL, updated_at INTEGER NOT NULL,
  revision INTEGER NOT NULL DEFAULT 1, deleted_at INTEGER
) STRICT;
CREATE INDEX ix_playlist_entries ON playlist_entries(playlist_id, rank) WHERE deleted_at IS NULL;

CREATE TABLE favorites (
  entity_id TEXT PRIMARY KEY REFERENCES entities(id) ON DELETE CASCADE,
  created_at INTEGER NOT NULL, updated_at INTEGER NOT NULL,
  revision INTEGER NOT NULL DEFAULT 1, deleted_at INTEGER
) STRICT;

CREATE TABLE devices (
  id TEXT PRIMARY KEY, name TEXT NOT NULL, is_self INTEGER NOT NULL DEFAULT 0,
  created_at INTEGER NOT NULL, revoked_at INTEGER
) STRICT;

CREATE TABLE playback_history (
  id TEXT PRIMARY KEY,
  entity_id TEXT REFERENCES entities(id) ON DELETE SET NULL,
  title_snapshot TEXT NOT NULL, subtitle_snapshot TEXT,
  started_at INTEGER NOT NULL, ended_at INTEGER,
  played_ms INTEGER NOT NULL DEFAULT 0, end_position_ms INTEGER, duration_ms INTEGER,
  completed INTEGER NOT NULL DEFAULT 0,
  device_id TEXT REFERENCES devices(id),
  created_at INTEGER NOT NULL, updated_at INTEGER NOT NULL,
  revision INTEGER NOT NULL DEFAULT 1, deleted_at INTEGER
) STRICT;
CREATE INDEX ix_history_started ON playback_history(started_at DESC);
CREATE INDEX ix_history_entity ON playback_history(entity_id, started_at DESC);

CREATE TABLE playback_positions (
  entity_id TEXT PRIMARY KEY REFERENCES entities(id) ON DELETE CASCADE,
  position_ms INTEGER NOT NULL, duration_ms INTEGER,
  device_id TEXT REFERENCES devices(id),
  created_at INTEGER NOT NULL, updated_at INTEGER NOT NULL,
  revision INTEGER NOT NULL DEFAULT 1, deleted_at INTEGER
) STRICT;

CREATE TABLE queue_items (         -- restores the queue after a restart
  position INTEGER PRIMARY KEY,
  entity_id TEXT NOT NULL REFERENCES entities(id) ON DELETE CASCADE
) STRICT;

CREATE TABLE settings (            -- library-scoped values only; app preferences live in JSON
  key TEXT PRIMARY KEY, value_json TEXT NOT NULL, updated_at INTEGER NOT NULL
) STRICT;

-- Sync groundwork: changes are recorded, nothing is transmitted
CREATE TABLE sync_changes (
  seq INTEGER PRIMARY KEY AUTOINCREMENT,
  table_name TEXT NOT NULL, row_id TEXT NOT NULL, field_group TEXT NOT NULL,
  op TEXT NOT NULL CHECK (op IN ('upsert','delete')),
  revision INTEGER NOT NULL, device_id TEXT REFERENCES devices(id),
  payload_json TEXT, changed_at INTEGER NOT NULL,
  UNIQUE (table_name, row_id, field_group)
) STRICT;
CREATE TABLE sync_state (
  peer_id TEXT PRIMARY KEY, last_sent_seq INTEGER NOT NULL DEFAULT 0,
  remote_cursor TEXT, updated_at INTEGER NOT NULL
) STRICT;

-- Holds normalised text; see searchText() in SqliteLibraryStore.cpp.
CREATE VIRTUAL TABLE search_index USING fts5(
  entity_id UNINDEXED, kind UNINDEXED, title, people, collection, tokenize = 'trigram'
);
```

The schema version is kept in `PRAGMA user_version`. Each connection sets `foreign_keys = ON`; the database uses WAL mode. The file is backed up before every migration.

### Draft for later migrations

These are created in the phase that needs them, so they can still change.

```sql
-- 002: adds media_kind and path to playback_history; see Migrations/002_history_source.sql

-- 003: when a video was watched to its end (Phase 5)

-- Later: series and anime (Phase 9). Until then series are put together from
-- file and folder names whenever the library is read; see Core/Library/VideoName.h.
-- Details from AniList are cached as files, and corrections by the user are in
-- the settings (anime.choices). List sync
-- keeps only the last agreed progress there (anime.agreed), so no tables yet.
CREATE TABLE series (
  id TEXT PRIMARY KEY REFERENCES entities(id) ON DELETE CASCADE,
  series_type TEXT NOT NULL CHECK (series_type IN ('tv','anime')),
  title TEXT NOT NULL, sort_title TEXT NOT NULL, original_title TEXT, description TEXT
) STRICT;
CREATE TABLE seasons (
  id TEXT PRIMARY KEY REFERENCES entities(id) ON DELETE CASCADE,
  series_id TEXT NOT NULL REFERENCES series(id), number INTEGER NOT NULL, title TEXT,
  UNIQUE (series_id, number)
) STRICT;
CREATE TABLE episodes (
  id TEXT PRIMARY KEY REFERENCES entities(id) ON DELETE CASCADE,
  season_id TEXT NOT NULL REFERENCES seasons(id),
  number REAL NOT NULL, absolute_number REAL, title TEXT, air_date TEXT, duration_ms INTEGER
) STRICT;
CREATE INDEX ix_episodes_season ON episodes(season_id, number);
CREATE TABLE external_media_ids (
  entity_id TEXT NOT NULL REFERENCES entities(id) ON DELETE CASCADE,
  provider TEXT NOT NULL, external_id TEXT NOT NULL,
  match_source TEXT NOT NULL, confidence REAL, updated_at INTEGER NOT NULL,
  PRIMARY KEY (entity_id, provider)
) STRICT;
CREATE INDEX ix_external_lookup ON external_media_ids(provider, external_id);
CREATE TABLE anime_entries (       -- services list most seasons as separate entries
  season_id TEXT PRIMARY KEY REFERENCES seasons(id) ON DELETE CASCADE,
  format TEXT, episode_count INTEGER, airing_status TEXT
) STRICT;
CREATE TABLE anime_watch_progress (
  season_id TEXT PRIMARY KEY REFERENCES seasons(id) ON DELETE CASCADE,
  status TEXT NOT NULL CHECK (status IN ('watching','planned','paused','dropped','completed','rewatching')),
  episodes_watched INTEGER NOT NULL DEFAULT 0, rewatch_count INTEGER NOT NULL DEFAULT 0,
  score REAL, created_at INTEGER NOT NULL, updated_at INTEGER NOT NULL,
  revision INTEGER NOT NULL DEFAULT 1, deleted_at INTEGER
) STRICT;

-- 005: outgoing queues (Phase 10)
CREATE TABLE scrobble_queue (
  id INTEGER PRIMARY KEY, history_id TEXT UNIQUE REFERENCES playback_history(id),
  artist TEXT NOT NULL, track TEXT NOT NULL, album TEXT, duration_ms INTEGER,
  played_at INTEGER NOT NULL, attempts INTEGER NOT NULL DEFAULT 0,
  next_attempt_at INTEGER, last_error TEXT
) STRICT;
CREATE TABLE remote_sync_queue (
  id INTEGER PRIMARY KEY, provider TEXT NOT NULL,
  entity_id TEXT NOT NULL REFERENCES entities(id),
  payload_json TEXT NOT NULL, state TEXT NOT NULL DEFAULT 'pending',
  attempts INTEGER NOT NULL DEFAULT 0, next_attempt_at INTEGER, last_error TEXT,
  created_at INTEGER NOT NULL,
  UNIQUE (provider, entity_id)
) STRICT;
```

## 6. UI designs

The 14 Stitch screens are HTML, so they are a visual reference to rebuild in QML, not code to reuse. All 14 share the same tokens, which become one `Theme.qml` with the dark and light colours.

| Screen | Phase |
|---|---|
| App shell (sidebar, mini player) | 2 |
| Video player, fullscreen | 2 (basic), 5; aspect, crop, frame step and screenshots were built in December 2026 |
| Music library | 3 |
| Settings | 3 onward; a section appears when its feature exists |
| Now playing, queue, playlists and favorites, history, home | 4 |
| Video library | 5 (basic), 8; films and series were built in December 2026 |
| Open URL | 7 |
| Anime detail | 9; covers, descriptions and matching were built in December 2026, AniList accounts as well; MyAnimeList not yet |
| Plugin list, including repositories and `.tplug` install | 9 |
| Scraper (nepu.to) | **Not planned** |

Where the designs and the spec disagree:

- **nepu.to scraper, and sending its streams to TempestDL.** Not part of this plan. The site offers films and series through unlicensed mirrors, so the screen, its plugin card and the bridge are excluded.
- **"Add Repo URL" and "Install .tplug".** Included. The spec now calls for runtime plugins; see section 4.1.
- **Lyrics (LRC).** In the designs but not in the spec. Built in December 2026: `.lrc` files, then tags, then lrclib.net. The lookup is off until the user switches it on, and only asks while the lyrics are visible. LRCLIB needs no key and states no terms against use in apps, but it also does not say who holds the rights to the lyrics. It asks programs to name themselves with a link; add the link once the project has a public page. Korean gets a reading by the Revised Romanization rules and kana by Hepburn. **Open:** readings for kanji, through Windows' `JapanesePhoneticAnalyzer` or `IFELanguage`. Both return nothing unless Windows' Japanese language pack is installed, so this needs a PC that has it.
- **Name.** The designs say "TempestPlay v3.0". The app will use "TempestPlayer" and its real version.

## 7. MVP steps

Each step is one or a few commits. It is finished when it builds with MSVC and its check passes.

### Phase 1: Foundation
1. Git repository, `.gitignore`, CMake presets (debug, release), vcpkg manifest. *Check: an empty app builds and runs from a clean clone.*
2. Layer targets and the dependency check. *Check: a forbidden link fails configure.*
3. Qt Test harness and a GitHub Actions Windows build. *Check: `ctest` passes locally and in CI.*
4. Logging with rotation and redaction. *Check: tests for rotation and for a fake token never reaching the file.*
5. SQLite wrapper, migration runner, migration 001. *Check: fresh create, upgrade, rollback on failure, foreign keys enforced.*
6. JSON settings and the Credential Manager wrapper. *Check: round trips, a corrupt settings file recovers, secrets can be deleted.*
7. Core models and interfaces, with a fake playback engine for tests.

### Phase 2: Playback
1. Fetch the pinned libmpv by hash and generate the import library.
2. **Rendering prototype and go/no-go decision.** *Pass: 1080p and 4K HEVC with d3d11va; styled ASS subtitles; QML overlay on top; 50 resizes and fullscreen switches without a crash; 30 minutes without steady memory growth; no D3D11 debug-layer errors.* If it fails, use the OpenGL fallback. **Results come to you before work continues.**
3. `MpvPlaybackEngine`. *Check: the same contract tests pass for the fake and mpv engines.*
4. Playback controller and unified state. *Check: state-machine tests, including missing and corrupt files.*
5. `Theme.qml`, app shell, mini player, basic video page.

**Prototype result (16 December 2026): passed, libmpv over Direct3D 11 is confirmed.** On an RTX 5060 Ti, 1080p and 4K 10-bit HEVC at 60 fps played with d3d11va. Styled ASS subtitles and QML overlays were correct, and 50 resizes plus 50 fullscreen switches caused no crash. A 30-minute 4K run dropped no frames and memory stayed level. **Not done:** the D3D11 debug-layer check, because Windows' Graphics Tools could not be installed. Run it before a public release. Other graphics cards are untested.

### Phase 3: Music library
Status: done.

- Tags are edited in a hidden copy next to the file, which is read back before it takes the file's place. This also works while the player has the file open. Only fields the user changed are written.
- Several artists are written like beets and TempestDL do it: all names in `ARTIST`, and the list in `ARTISTS`. MP3 files get ID3v2.4 tags.

1. Background scanner with cancel and progress. *Check: Unicode and long paths, locked files, unplugged drives.*
2. TagLib reader for every format in the spec. *Check: small generated fixtures per format, plus corrupt ones.*
3. Import and moved-file matching. *Check: moved, renamed, retagged and duplicate files.*
4. Artwork extraction, thumbnails and cache.
5. Watcher plus periodic scan. *Check: a file added during a missed event is still found.*
6. Search and filters. *Check: Japanese titles; results in under 100 ms with 50,000 synthetic tracks.*
7. Music library screen and library-folder settings.
8. Tag editing, written to a temporary copy and then swapped in. *Check: a failed write leaves the original intact.*

### Phase 4: Music experience
Status: done, including the full-window "now playing" screen.

- `tst_audiooutput` captures the real output: a tone cut into two WAV files comes out with no sample added or missing. AAC files can still have up to about 15 ms of padding at their end, because FFmpeg does not trim it.
- Windows shows an application's name in its media panel only if a Start menu shortcut carries the same AppUserModelID (`TempestPlayer.TempestPlayer`). The installer has to create that shortcut.
- Equalizer bands are changed inside the running filter, because replacing mpv's filter clicks. New files start with the current values, and the volume is lowered by the curve's peak so that raised bands do not distort.
- If the chosen output device is unplugged, the Windows default is used until it is back.
- Keyboard shortcuts are listed in `Presentation/Shortcuts.qml` and shown with F1. They cannot be changed by the user yet.

1. Queue, shuffle, repeat, restore on restart, queue screen.
2. Playlists with M3U/M3U8 import and export.
3. Favorites, history, recently played and added, and the home screen.
4. Gapless and ReplayGain. *Check: no silence at a track boundary in captured output.*
5. Equalizer, speed, output device selection.
6. SMTC, media keys, keyboard shortcuts.

### Phase 5: Basic video
Built, except for the test in step 6. A video counts as watched from 90 % on. Its position is stored every 5 seconds.

1. Fullscreen with auto-hiding controls, seek, speed.
2. Audio and subtitle track selection, external subtitles, subtitle delay.
3. Resume positions and video history. *Check: the position survives a forced exit.*
4. Keep the display awake while video plays, and release it on pause.
5. Basic video library screen.
6. Portable build with `windeployqt`, libmpv and `THIRD_PARTY_LICENSES`. *Check: it runs on a Windows machine without developer tools.*

## 8. Development setup

Required: Visual Studio 2022 Build Tools (C++ workload with CMake), vcpkg, and Qt 6.12.1 for MSVC 2022 x64. See `README.md`.

## Sources

- YouTube quota: <https://developers.google.com/youtube/v3/determine_quota_cost>
- Qt WebView: <https://doc.qt.io/qt-6.12/qtwebview-index.html>
- mpv 0.42.0 source: `include/mpv/render_d3d11.h`, `DOCS/client-api-changes.rst`, `RELEASE_NOTES`, `meson.build` at <https://github.com/mpv-player/mpv/tree/v0.42.0>
- LGPL libmpv builds: <https://github.com/zhongfly/mpv-winbuild>
- MpvQt 1.2.1: <https://github.com/KDE/mpvqt>
- Qt: <https://www.phoronix.com/news/Qt-6.12-LTS-Released>, <https://doc.qt.io/qt-6.12/windows.html>, <https://doc.qt.io/qt-6.12/qt-releases.html>
- TagLib: <https://taglib.org/>
- SQLite: <https://sqlite.org/releaselog/3_53_3.html>, <https://www.versio.io/en/product-release-end-of-life-eol-sqlite-team-sqlite.html>
- QtKeychain: <https://raw.githubusercontent.com/frankosterfeld/qtkeychain/main/ChangeLog>
- vcpkg ports, release 2026.10.16: <https://github.com/microsoft/vcpkg/tree/2026.10.16/ports>
- GStreamer: <https://gstreamer.freedesktop.org/releases/1.28/>
- Discord: <https://docs.discord.com/developers/discord-social-sdk/development-guides/setting-rich-presence>
- AniList: <https://docs.anilist.co/guide/rate-limiting>
