CREATE TABLE settings (
	key   TEXT PRIMARY KEY,
	value TEXT NOT NULL
);

CREATE TABLE llm_profiles (
	id          BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
	name        TEXT NOT NULL UNIQUE,
	provider    TEXT NOT NULL CHECK (provider IN ('anthropic', 'openai')),
	model       TEXT NOT NULL,
	base_url    TEXT,
	api_key_env TEXT,
	created_at  TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE TABLE feeds (
	id          BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
	source_url  TEXT NOT NULL UNIQUE,
	title       TEXT,
	ad_mode     TEXT NOT NULL DEFAULT 'cut' CHECK (ad_mode IN ('cut', 'markers')),
	llm_profile TEXT,
	added_at    TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE TABLE watch_dirs (
	id          BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
	path        TEXT NOT NULL UNIQUE,
	ad_mode     TEXT NOT NULL DEFAULT 'cut' CHECK (ad_mode IN ('cut', 'markers')),
	llm_profile TEXT,
	recursive   BOOLEAN NOT NULL DEFAULT true,
	added_at    TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE TABLE episodes (
	id             BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
	feed_id        BIGINT REFERENCES feeds(id) ON DELETE CASCADE,
	watch_dir_id   BIGINT REFERENCES watch_dirs(id) ON DELETE CASCADE,
	source         TEXT NOT NULL,
	sha256         TEXT NOT NULL UNIQUE,
	title          TEXT,
	duration_s     DOUBLE PRECISION,
	out_duration_s DOUBLE PRECISION,
	status         TEXT NOT NULL DEFAULT 'pending' CHECK (status IN ('pending', 'downloading', 'transcribing', 'detecting', 'processing', 'done', 'error')),
	error          TEXT,
	output_path    TEXT,
	created_at     TIMESTAMPTZ NOT NULL DEFAULT now(),
	updated_at     TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE INDEX episodes_status_idx ON episodes(status);

CREATE TABLE segments (
	id                 BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
	episode_id         BIGINT NOT NULL REFERENCES episodes(id) ON DELETE CASCADE,
	original_start_s   DOUBLE PRECISION NOT NULL,
	original_end_s     DOUBLE PRECISION NOT NULL,
	start_s            DOUBLE PRECISION NOT NULL,
	end_s              DOUBLE PRECISION NOT NULL,
	confidence         DOUBLE PRECISION,
	reason             TEXT,
	transcript_excerpt TEXT,
	action             TEXT NOT NULL DEFAULT 'removed' CHECK (action IN ('removed', 'kept', 'marker')),
	false_positive     BOOLEAN NOT NULL DEFAULT false,
	user_edited        BOOLEAN NOT NULL DEFAULT false
);

CREATE INDEX segments_episode_idx ON segments(episode_id);

CREATE TABLE transcripts (
	episode_id BIGINT NOT NULL REFERENCES episodes(id) ON DELETE CASCADE,
	kind       TEXT NOT NULL CHECK (kind IN ('before', 'after')),
	text       TEXT,
	segments   JSONB,
	PRIMARY KEY (episode_id, kind)
);
