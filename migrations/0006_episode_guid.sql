ALTER TABLE episodes ADD COLUMN guid TEXT;
CREATE INDEX episodes_feed_idx ON episodes(feed_id, guid);
