ALTER TABLE episodes ADD COLUMN size_bytes BIGINT;
ALTER TABLE episodes ADD COLUMN mtime BIGINT;

CREATE INDEX episodes_source_idx ON episodes(source);
