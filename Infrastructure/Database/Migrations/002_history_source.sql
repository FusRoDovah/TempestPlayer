-- Files played without being in the library need to be found again.
ALTER TABLE playback_history ADD COLUMN media_kind TEXT NOT NULL DEFAULT 'music'
  CHECK (media_kind IN ('music','video'));
ALTER TABLE playback_history ADD COLUMN path TEXT;
