ALTER TABLE episodes DROP CONSTRAINT IF EXISTS episodes_sha256_key;
DROP INDEX IF EXISTS episodes_source_idx;
ALTER TABLE episodes ADD CONSTRAINT episodes_source_key UNIQUE (source);
