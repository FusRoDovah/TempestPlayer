# TempestPlayer — Project Specification for Claude

## 1. Project Overview

Build **TempestPlayer**, a desktop-first music and video player that will eventually become part of a larger Tempest ecosystem.

**Current state:** TempestPlayer does not exist yet. This is a greenfield project. The only existing Tempest application is **TempestDL**, a separate, standalone media downloader and processor. TempestPlayer must integrate with TempestDL but must not depend on it.

TempestPlayer should combine a traditional media player with music-library management, video playback, anime organization, network media support, and external service integrations.

The application should:

- Play local music and video files.
- Play compatible network streams and direct media URLs.
- Organize music, movies, TV shows, and anime.
- Manage playlists, favorites, watch history, and playback progress.
- Integrate with TempestDL.
- Support Discord Rich Presence for music and video.
- Support Last.fm scrobbling.
- Support anime metadata and watch tracking through AniList and MyAnimeList.
- Later, synchronize libraries and playback progress across desktop and mobile devices.

The application must remain fully usable for local playback without an account, internet connection, or cloud service.

Development decisions:

- **Initial target: Windows 10/11 (x64).** Linux and macOS are not required yet, but avoid Windows-only code outside clearly marked platform modules.
- Future targets: mobile (Android first, iOS possibly later).
- Shared cross-platform core codebase.
- Local-first architecture with optional synchronization.
- Tempest applications work independently while integrating with one another.

The visual design will be developed separately in Google Stitch. Focus on architecture, functionality, data models, and interfaces between components. Build only the minimal UI needed for functional testing.

---

## 2. Technology Stack

Preferred technologies:

- C++20
- Qt 6 (current LTS or latest stable 6.x; verify the version before starting)
- QML for the presentation layer
- CMake (with CMake presets), MSVC toolchain on Windows
- vcpkg (manifest mode) or an equivalent reproducible way to fetch non-Qt dependencies
- **libmpv** for audio and video playback (see Section 2.1)
- TagLib 2.x for audio metadata reading and writing
- SQLite for the local database
- Qt Network for HTTP and API integrations
- JSON for configuration and data exchange
- Catch2 or Qt Test for automated tests
- QtKeychain (or direct Windows Credential Manager calls) for secrets

Keep the playback engine behind an abstraction layer so the multimedia backend can be replaced without rewriting the rest of the application.

Keep business logic independent of QML.

### 2.1 Playback backend decision

Default to **libmpv** as the first backend, behind the abstraction layer. Before committing, write a short comparison of libmpv vs GStreamer (and optionally Qt Multimedia's FFmpeg backend) and confirm the choice with me.

Reasons to lean libmpv:

- Accurate ASS/SSA subtitle rendering through libass, which matters for anime.
- Hardware decoding on Windows (d3d11va, dxva2) works with little setup.
- Built-in gapless audio, ReplayGain, playback speed, audio delay, subtitle delay, track selection, screenshots, frame stepping, and network streams (HTTP, HLS, DASH, RTSP via FFmpeg).
- Widely used by modern Qt players, so integration patterns exist.

Known risks to investigate early (in a prototype, not after building on top of it):

- **Qt Quick rendering on Windows.** Qt 6 defaults to Direct3D 11 for Qt Quick, while the libmpv render API is OpenGL-based. Evaluate forcing the OpenGL RHI backend, or embedding a native mpv window, and pick one approach.
- **Crossfade** is not native in mpv. Decide whether it is done with a second player instance or deferred.
- **Equalizer** would use mpv's audio filters (lavfi). Confirm this is acceptable.
- **Licensing.** Build or obtain libmpv and FFmpeg in an LGPL-compatible configuration unless we decide otherwise. Document the license of every bundled DLL.
- **Packaging.** libmpv and FFmpeg DLLs must ship with the app. Plan for this in the build.

---

## 3. Music Player

Support common audio formats:

- FLAC
- MP3
- WAV
- AAC / M4A
- Opus
- OGG Vorbis

Features:

- Automatic library scanning.
- Folder-based library import.
- Metadata extraction and editing.
- Artist, album, genre, and track organization.
- Album artwork extraction, retrieval, and caching.
- Search and filtering.
- Play queues.
- Playlists (plus M3U/M3U8 import and export).
- Favorites.
- Shuffle and repeat.
- Gapless playback.
- Crossfade (may be deferred, see Section 2.1).
- Playback speed control.
- Equalizer.
- ReplayGain.
- Playback history.
- Recently played and recently added sections.
- Keyboard shortcuts and Windows media keys / System Media Transport Controls (SMTC).
- Configurable audio output device where supported (WASAPI).

Keep metadata separate from physical file paths. Moving or renaming a file should not create an unrelated library item if it can be identified reliably (for example by content hash plus tags).

---

## 4. Video Player

TempestPlayer should be a capable general-purpose video player, comparable in day-to-day functionality to VLC or mpv.

Support common formats and containers, including:

- MP4
- MKV
- AVI
- MOV
- WebM

Features:

- Hardware-accelerated decoding where supported.
- Fullscreen playback.
- Playback speed control.
- Aspect-ratio selection.
- Crop and zoom.
- Frame-by-frame navigation.
- Screenshots.
- Multiple audio tracks.
- Audio delay adjustment.
- Embedded subtitles.
- External subtitle files.
- SRT, ASS, and SSA subtitle formats, with full ASS styling.
- Subtitle timing adjustment.
- Resume playback.
- Playback history.
- Configurable preferred audio and subtitle languages.
- Prevent the screen from sleeping during video playback.

Keep audio and video playback under one unified playback abstraction while allowing specialized audio and video functionality.

---

## 5. Network Media and URL Playback

Support compatible network media sources:

- HTTP and HTTPS direct media URLs.
- HLS.
- MPEG-DASH.
- RTSP, where supported.

Features:

- URL input.
- Network playback.
- Buffering management.
- Playback error reporting.
- Stream information and diagnostics.
- Network playback history.
- Audio-only playback where applicable.

Distinguish between a direct media URL and an ordinary webpage URL. A webpage is not automatically a playable stream. Resolving webpages into streams is out of scope for the core player; if ever added, it goes in an optional, separately maintained plugin.

Respect provider terms, copyright, access restrictions, and applicable law. Do not implement DRM circumvention or access-control bypasses.

---

## 6. Unified Media Library

Support multiple media categories:

- Music
- Movies
- TV shows
- Anime
- Other videos

Use separate domain models where media types have different metadata, but share common functionality:

- Search.
- Favorites.
- Artwork.
- Collections.
- Playback history.
- Resume positions.
- Metadata management.

For episodic media, represent series, seasons, and episodes separately.

The database should support series-episode relationships and external metadata identifiers.

---

## 7. Anime Library and Plugin (TempestAnime)

Create an extensible plugin system with a dedicated anime plugin, provisionally named **TempestAnime**.

Do not put provider-specific logic inside the core playback engine or main application.

### Scope for the first version: metadata and tracking only

- Search for anime (AniList, MyAnimeList).
- Retrieve metadata, descriptions, and artwork.
- Retrieve series and episode information where the provider offers it.
- Match local anime files to series and episode numbers (parse common release filename patterns).
- Import anime into the local library.
- Track watch progress.
- Maintain watching, planned, paused, dropped, completed, and rewatching statuses.
- Store episode history.
- Match local entries to external metadata services.

### Deferred: playback source adapters

Adapters that find playback sources on external websites are **not** part of the first version. Design the plugin interface so a source adapter *could* be added later, but do not implement any. If added later, they must use official APIs or explicitly permitted methods only, and must never bypass DRM, authentication, paywalls, or other access controls.

### Plugin architecture

Use provider-specific adapters behind a shared interface. Suggested structure:

```
Plugins/
  Anime/
    PluginAPI/
    Metadata/
    Matching/
    Models/
    Providers/      (AniList, MyAnimeList metadata adapters)
```

The main application should not need to know how an individual provider works. Adapters return normalized metadata to the application. New providers should be addable without modifying the core application.

Plugins are loaded at runtime so TempestPlayer can be extended without rebuilding it. Plugins shipped with the app use the same public, versioned plugin API as plugins made by others.

- Users can install a plugin from a local `.tplug` package or from a plugin repository URL they add.
- Every plugin has a manifest (ID, version, API version, type, requested permissions). The user sees the permissions before installing.
- Plugins can be enabled, disabled, updated, and removed individually.
- A failing plugin must not crash the application or block local playback.

---

## 8. AniList and MyAnimeList Integration

Use official APIs and authentication. The facts below were checked in December 2026, but re-verify them against the official docs before implementing:

- **AniList:** GraphQL API at `graphql.anilist.co`. OAuth2 (authorization code or implicit grant). Normal rate limit is 90 requests/minute, but the docs currently state the API is in a degraded state limited to **30 requests/minute**, and the rate-limit headers do not reflect this. Design for the lower limit and back off on HTTP 429.
- **MyAnimeList:** REST API v2 with OAuth2 + PKCE. MAL supports only the **`plain`** PKCE challenge method (not S256). Requires a registered client ID. Access tokens expire and must be refreshed with the refresh token; read `expires_in` from the response rather than hardcoding a lifetime. The API has limited per-episode data, so do not rely on it for episode titles.
- Use a loopback redirect (`http://127.0.0.1:<port>/callback`) or another method the provider permits for desktop apps. Never embed a client secret in the shipped binary if the flow can avoid it.

### Features

- Account authentication and disconnect.
- Import anime lists.
- Match local entries to external entries.
- Import watch status, episode progress, and scores where supported.
- Update watch progress and completion status.
- Synchronize local and remote changes.
- Handle failed or delayed synchronization.

### Matching and identifiers

Store external identifiers separately:

- Internal Tempest UUID.
- AniList ID.
- MyAnimeList ID.
- Other provider IDs, where applicable.

Never use an external service ID as the primary database identifier. AniList exposes the MAL ID for most entries (`idMal`); use it for cross-matching. Implement reliable matching to avoid duplicates.

### Synchronization behavior

Users should be able to configure:

- Which services are connected.
- Which service is the preferred source of truth.
- Whether progress updates are automatic.
- Whether scores and statuses are synchronized.
- Whether synchronization happens immediately or periodically.

Handle conflicts explicitly. Never silently overwrite progress when two services or devices disagree.

Queue changes when offline and retry safely, respecting rate limits, when connectivity returns.

---

## 9. Automatic Anime Episode Tracking

When an episode finishes:

1. Identify the series.
2. Identify the season and episode, if available.
3. Update local playback history.
4. Update local anime watch progress.
5. Queue updates for connected AniList and MyAnimeList accounts.
6. (Later, with TempestSync) Queue the change for other TempestPlayer devices.

Use a configurable completion threshold (for example, 85% watched or credits reached) rather than marking an episode watched whenever playback stops.

Handle manual progress changes, partially watched episodes, rewatches, and never decreasing remote progress by accident.

---

## 10. Discord Rich Presence

Implement Rich Presence as one shared integration service for music and video. It receives normalized playback information from the player and never talks to the playback engine directly.

### Implementation approach (verified December 2026, re-check before implementing)

- The legacy **Discord Game SDK is deprecated** ("no longer maintained"). Do not use it.
- Discord's current recommendation is the **Discord Social SDK**. It supports setting Rich Presence **without account linking/OAuth**: set the application ID and call `UpdateRichPresence`. This path talks to the locally running Discord desktop client over RPC, so the client must be running.
- The Social SDK supports activity types such as **Listening** and **Watching** (use Listening for music and Watching for video, not Playing), and `SetStatusDisplayType` to show the track or show title instead of the app name.
- The Social SDK is aimed at games. Confirm in its terms that a media player may use it. If it may not, or if it adds too much weight, fall back to the local IPC Rich Presence protocol through a small, maintained C/C++ library, isolated behind the same interface.
- Album art in presence requires a public image URL. Do not upload local files anywhere to get one. Use external artwork URLs only when they are already known (for example from AniList), otherwise use a default asset.

### Music presence

- Track title, artist, album.
- Album artwork where a URL is available.
- Elapsed time and duration.
- Playing, paused, and stopped states.

### Video presence

- Movie or anime title.
- Series title, season and episode number, episode title where applicable.
- Artwork or thumbnail where a URL is available.
- Progress and duration.
- Playing, paused, and stopped states.

### Requirements

- Update presence when media changes, and timestamps when playback starts or resumes.
- Reflect pause and stop states; clear presence when playback ends or the app closes.
- Reconnect gracefully if Discord is not running or restarts.
- Allow users to disable Rich Presence, and to hide titles or other identifying details.
- Never expose local file paths or private library information.
- Rate-limit presence updates (do not update on every position tick).

Official reference: https://docs.discord.com/developers/discord-social-sdk/development-guides/setting-rich-presence

---

## 11. Last.fm Integration

Support Last.fm scrobbling for music. Verify against https://www.last.fm/api before implementing.

- Desktop authentication flow (`auth.getToken` → user approves in browser → `auth.getSession`). Session keys do not expire unless revoked; store the key in Credential Manager.
- `track.updateNowPlaying` when a track starts. Do not retry failed now-playing requests.
- `track.scrobble` when the track is longer than 30 seconds and has played for at least half its duration or 4 minutes, whichever comes first.
- Offline scrobble queue persisted in SQLite. Send cached scrobbles in order, in batches of up to 50, before new ones.
- Retry failed submissions; on error 9 (invalid session) prompt the user to re-authenticate.
- Configurable behavior and enable/disable controls.

Keep Last.fm separate from the core playback engine.

---

## 12. TempestDL Integration

TempestDL already exists as a separate application. Treat it as an external project: do not modify it from this repository, and do not assume its internals. If you need details (output folder layout, file naming, metadata it writes), ask me or read its repository/docs when I provide them.

TempestDL handles acquisition and processing. TempestPlayer handles playback and library management.

Integration methods, in order of preference:

1. Watched folders (TempestDL output folder monitored with `QFileSystemWatcher` plus a periodic fallback scan, since watchers can miss events on Windows).
2. Import manifests (a small JSON file TempestDL writes next to new media, describing it). Define a versioned manifest schema that both apps can share.
3. Metadata exchange through embedded tags.
4. Optional local API later, only if needed.

New media from TempestDL should be detected and imported without a full library rescan. Both applications must stay independently usable.

---

## 13. TempestSync (design now, build later)

Do not build TempestSync in the first version. Design the data model so it can be added without restructuring:

- Stable UUIDs on every syncable entity.
- `created_at`, `updated_at`, revision counter, and soft-delete flag on syncable tables.
- A local change log (`sync_changes`) written in the same transaction as each user change.

When it is built later, it should synchronize library metadata, playlists, favorites, playback history and positions, anime progress, artwork references, device information, and selected preferences; with change-based, idempotent operations, explicit conflict resolution, offline queues, authentication, encrypted transport, secure token storage, and device registration/revocation.

Never copy one device's SQLite file over another's. Keep media-file sync separate from metadata sync. Prioritize a local-first design that can later support LAN sync, a self-hosted server, or a cloud service.

---

## 14. Architecture

Use a modular, layered architecture:

```
TempestPlayer/
  Core/
    Playback/        (IPlaybackEngine, playback state, queue)
    Library/
    Metadata/
    Models/
  Application/
    Services/
    Controllers/
    Commands/
  Infrastructure/
    Database/
    Filesystem/
    Networking/
    Cache/
    Secrets/         (Credential Manager wrapper)
    Platform/
      Windows/       (SMTC, media keys, power management)
  Backends/
    Mpv/             (libmpv implementation of IPlaybackEngine)
  Integrations/
    Discord/
    LastFM/
    AniList/
    MyAnimeList/
    TempestDL/
  Plugins/
    Anime/
  Presentation/
    QML/
    ViewModels/
  Tests/
```

Architecture principles:

- Core has no dependency on QML, Qt Quick, libmpv, or any integration.
- Integrations depend on Core interfaces, never the other way around.
- Plugins are isolated from the core application.
- Use interfaces for replaceable services.
- No circular dependencies; enforce with separate CMake targets per layer.
- Run library scans, metadata retrieval, artwork processing, and network sync on background workers.
- Never block the UI thread.
- Structured logging (with log files in `%LOCALAPPDATA%`) and meaningful error reporting.
- Make components independently testable.

---

## 15. Database Design

Use SQLite for local storage (WAL mode, foreign keys on).

Suggested entities:

- tracks, artists, albums, genres
- videos, series, seasons, episodes
- anime_entries, anime_watch_progress
- external_media_ids
- media_files (path, size, hash, last seen; separate from metadata)
- playlists, playlist_entries
- playback_history, playback_positions
- favorites
- artwork
- settings
- scrobble_queue, remote_sync_queue
- devices, sync_state, sync_changes (schema only for now)

Use stable UUIDs for internal entities. Keep file paths, file hashes, metadata, and user preferences separate.

Use versioned migrations, transactions, appropriate indexes, and reliable error handling. Store artwork in a filesystem cache under `%LOCALAPPDATA%\TempestPlayer` and reference it from the database. The schema should allow new media types and metadata providers without major restructuring.

---

## 16. Settings and Secrets

- Non-secret settings: JSON or `QSettings` in `%APPDATA%\TempestPlayer`.
- Secrets (OAuth tokens, refresh tokens, Last.fm session key): **Windows Credential Manager** via QtKeychain or a thin wrapper in `Infrastructure/Secrets`. Never store secrets in SQLite, settings files, or logs.
- API client IDs come from build configuration, not hardcoded in source committed to git.

---

## 17. Future Mobile Support (design for, build later)

The first milestone is Windows desktop. Avoid decisions that make mobile unnecessarily hard:

- Shared core logic with no desktop-only assumptions.
- Platform-independent playback interface (a mobile build may use a different backend).
- Platform-specific audio, filesystem, and media-control implementations behind interfaces.
- Plan for background playback, lock-screen and Bluetooth controls, offline library access, and TempestSync.

Android Auto and Apple CarPlay are possible future integrations, not requirements.

---

## 18. Development Roadmap

### MVP (build this first)

**Phase 1 — Foundation**
- Repository and CMake project structure, presets, vcpkg manifest.
- Core interfaces.
- Logging.
- Test framework and CI-friendly test target.
- SQLite setup and migrations.
- Settings and Credential Manager wrapper.

**Phase 2 — Playback foundation**
- libmpv prototype inside Qt Quick on Windows (resolve the rendering approach first).
- Playback abstraction, controller, and unified playback state.
- Audio playback and basic video playback.

**Phase 3 — Music library**
- File scanning (background).
- TagLib metadata extraction.
- Artwork extraction and cache.
- Database models.
- Search and filtering.

**Phase 4 — Music experience**
- Queue management, playlists, favorites.
- Playback history, recently played/added.
- Gapless, ReplayGain, equalizer.
- Media keys and SMTC.

**Phase 5 (MVP part) — Basic video**
- Fullscreen, seek, speed, audio and subtitle track selection.
- External subtitles, subtitle delay.
- Resume positions and video history.

### After MVP

- **Phase 6 — Full video experience:** crop, zoom, aspect ratio, frame stepping, screenshots, preferences.
- **Phase 7 — Network media:** direct URLs, HLS/DASH/RTSP, buffering, diagnostics.
- **Phase 8 — Unified library:** movies, TV shows, series/episodes, shared search.
- **Phase 9 — Anime (metadata and tracking):** models, plugin interface, AniList/MAL metadata, filename matching, watch progress.
- **Phase 10 — Integrations:** Discord Rich Presence, Last.fm, AniList/MAL sync, automatic episode tracking.
- **Phase 11 — TempestDL integration:** folder monitoring, manifests, metadata exchange.
- **Phase 12 — TempestSync:** device registration, change tracking, conflicts, offline sync.
- **Phase 13 — Mobile readiness.**

---

## 19. General Development Requirements

- Prioritize maintainability and correctness over speed.
- Avoid monolithic classes.
- Use clear naming conventions.
- Document public interfaces.
- Add tests for core functionality.
- Handle missing, corrupted, or inaccessible media gracefully.
- Avoid hardcoding provider-specific behavior into core classes.
- Make integrations optional and independently configurable.
- Never require internet access for local playback.
- Keep credentials and tokens secure.
- Avoid unnecessary dependencies.
- Verify third-party API terms and library licenses before adoption, and keep a `THIRD_PARTY_LICENSES` file up to date.

---

## 20. Instructions for Claude

This is a **new, empty project**. There is no existing TempestPlayer code to inspect. TempestDL is a separate existing application; treat it only as an external integration target.

Do not generate the whole application at once.

First, before writing code:

1. Check the current versions and status of the key dependencies (Qt 6, libmpv, TagLib, SQLite, QtKeychain, Discord Social SDK) and flag anything in this spec that is out of date.
2. Write the libmpv vs GStreamer comparison from Section 2.1 and recommend a backend.
3. Identify technical risks (especially libmpv rendering in Qt Quick on Windows, packaging, and licensing).
4. Propose the repository layout, CMake target structure, and module boundaries.
5. Propose the initial database schema.
6. Propose a concrete plan for the MVP phases, broken into small, testable steps.

Present this plan and wait for my approval before scaffolding.

When implementation begins:

- Scaffold incrementally, starting with Phase 1. Make sure it builds and tests pass on Windows (MSVC) before moving on.
- Build and test each subsystem before starting the next.
- Commit in small, logical steps with clear messages.
- Ask before adding a new third-party dependency.
- Do not assume every feature must be implemented now. The goal is a solid, extensible foundation that can grow into the full Tempest ecosystem.
