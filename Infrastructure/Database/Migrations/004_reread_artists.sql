-- Songs list their artists separately now. Music files are read again at the
-- next scan; they keep their identity, history and playlists.
UPDATE media_files SET mtime_ms = -1 WHERE entity_id IN (SELECT id FROM tracks);
