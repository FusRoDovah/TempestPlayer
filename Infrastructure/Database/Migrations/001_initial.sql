-- Schema version 1. Released migrations are never edited; add a new one instead.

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
