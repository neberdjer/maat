// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "feed.h"

#include "audio/probe.h"
#include "config/config.h"
#include "config/settings.h"
#include "core/const.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/util.h"
#include "db/episodes.h"
#include "db/feeds.h"
#include "hash/hash.h"
#include "net/http.h"
#include "pipeline/pool.h"
#include "rss/parse.h"
#include "transcribe/whisper.h"
#include "vendor/sha256/sha256.h"

#include <json-c/json.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

struct feed_job {
	struct db_pool *db;
	long feed_id;
	char *url;
};

static void url_ext(const char *url, char *out, size_t cap) {
	size_t plen = strcspn(url, "?#");
	const char *slash = url, *dot = NULL;
	for (size_t i = 0; i < plen; i++) {
		if (url[i] == '/')
			slash = url + i + 1;
		else if (url[i] == '.')
			dot = url + i;
	}
	size_t elen = (dot && dot >= slash) ? (size_t)(url + plen - dot - 1) : 0;
	if (elen == 0 || elen >= cap) {
		snprintf(out, cap, "%s", MAAT_DEFAULT_AUDIO_EXT);
		return;
	}
	memcpy(out, dot + 1, elen);
	out[elen] = '\0';
}

static void ingest_item(struct db_pool *db, long feed_id, const char *dir,
						const struct rss_item *item, bool allow_private, struct json_object *known,
						const char *ffprobe) {
	// skip items we already have (from a prior poll) or have seen earlier in this
	// same feed (duplicate guids); mark seen so an in-feed dup never re-downloads.
	if (json_object_object_get_ex(known, item->guid, NULL)) return;
	json_object_object_add(known, item->guid, NULL);

	char stem[SHA256_HEX_SIZE], ext[16], path[MAAT_PATH_MAX];
	hash_sha256_hex(item->guid, strlen(item->guid), stem);
	url_ext(item->url, ext, sizeof ext);
	if (snprintf(path, sizeof path, "%s/%s.%s", dir, stem, ext) >= (int)sizeof path) return;

	if (http_get_file(item->url, path, NULL, allow_private) != 0) {
		log_warn("feed: download failed for %s", item->url);
		return;
	}

	if (!probe_is_audio(path)) {
		log_warn("feed: downloaded file is not audio, discarding %s", item->url);
		remove(path);
		return;
	}

	char sha[SHA256_HEX_SIZE];
	if (hash_file_sha256(path, sha) != 0) {
		log_warn("feed: cannot hash %s", path);
		return;
	}

	struct stat st;
	if (stat(path, &st) != 0) return;

	long id = episodes_feed_insert(db, feed_id, item->guid, path, sha, item->title,
								   (long)st.st_size, (long)st.st_mtime, probe_duration(ffprobe, path));
	if (id > 0) {
		log_info("new feed episode: %s", item->title);
		transcribe_submit(db, id);
	}
}

static void feed_run(void *arg) {
	struct feed_job *j = arg;

	bool allow_private = settings_get_int(j->db, "fetch_allow_private", 0) != 0;

	struct maat_buf resp = {0};
	long status = 0;
	if (http_get(j->url, &resp, &status, allow_private) != 0 || status >= 400) {
		log_warn("feed: fetch failed (%ld) %s", status, j->url);
		maat_buf_free(&resp);
		return;
	}

	struct rss_item *items = NULL;
	size_t n = 0;
	rss_parse(resp.data ? resp.data : "", resp.len, &items, &n);
	maat_buf_free(&resp);

	char dir[MAAT_PATH_MAX];
	if (snprintf(dir, sizeof dir, "%s/%s/%ld", config()->data_dir, MAAT_FEEDS_SUBDIR, j->feed_id) <
			(int)sizeof dir &&
		paths_mkdir_p(dir) == 0) {
		struct json_object *known = episodes_known_guids(j->db, j->feed_id);
		char *ffprobe = settings_get(j->db, "ffprobe_bin", MAAT_FFPROBE_BIN);
		for (size_t i = 0; i < n; i++)
			ingest_item(j->db, j->feed_id, dir, &items[i], allow_private, known, ffprobe);
		free(ffprobe);
		json_object_put(known);
	} else {
		log_warn("feed: cannot create dir for feed %ld", j->feed_id);
	}

	rss_items_free(items, n);
}

static void feed_free(void *arg) {
	struct feed_job *j = arg;
	free(j->url);
	free(j);
}

void feed_submit(struct db_pool *db, long feed_id, const char *url) {
	struct feed_job *j = calloc(1, sizeof *j);
	if (!j) return;
	j->db = db;
	j->feed_id = feed_id;
	j->url = strdup(url);
	if (!j->url) {
		free(j);
		return;
	}
	pool_submit(POOL_NET, feed_run, j, feed_free);
}

static void submit_cb(long id, const char *url, void *ud) {
	feed_submit(ud, id, url);
}

void feed_enqueue_all(struct db_pool *db) {
	feeds_each(db, submit_cb, db);
}
