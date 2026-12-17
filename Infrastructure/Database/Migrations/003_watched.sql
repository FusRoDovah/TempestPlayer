-- A video counts as watched once it was played to its end. The position of a
-- finished video is zero.
ALTER TABLE playback_positions ADD COLUMN completed_at INTEGER;
