// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "scan.h"

#include "audio/probe.h"
#include "config/config.h"
#include "config/settings.h"
#include "core/const.h"
#include "core/log.h"
#include "db/episodes.h"
#include "db/watch_dirs.h"
#include "hash/hash.h"
#include "pipeline/pool.h"
#include "transcribe/whisper.h"
#include "vendor/sha256/sha256.h"

#include <dirent.h>
#include <json-c/json.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static bool is_audio(const char *name) {
	static const char *const exts[] = MAAT_AUDIO_EXTS;
	const char *dot = strrchr(name, '.');
	if (!dot) return false;
	for (int i = 0; exts[i]; i++) {
		if (strcasecmp(dot, exts[i]) == 0) return true;
	}
	return false;
}

static bool within_root(const char *resolved, const char *root) {
	char *rroot = realpath(root, NULL);
	if (!rroot) return false;
	size_t n = strlen(rroot);
	bool ok = strncmp(resolved, rroot, n) == 0 &&
			  (resolved[n] == '\0' || resolved[n] == '/' || strcmp(rroot, "/") == 0);
	free(rroot);
	return ok;
}

static bool roots_allow(const char *resolved) {
	const char *roots = config()->allowed_roots;
	if (!roots || !roots[0]) return true;

	char *dup = strdup(roots);
	if (!dup) return false;

	bool ok = false;
	for (char *save = NULL, *r = strtok_r(dup, ":", &save); r;
		 r = strtok_r(NULL, ":", &save)) {
		if (within_root(resolved, r)) {
			ok = true;
			break;
		}
	}

	free(dup);
	return ok;
}

bool scan_path_ok(const char *path, char *resolved, size_t cap) {
	char *rp = realpath(path, NULL);
	if (!rp) return false;

	struct stat st;
	bool ok = stat(rp, &st) == 0 && S_ISDIR(st.st_mode) && roots_allow(rp) &&
			  snprintf(resolved, cap, "%s", rp) < (int)cap;

	free(rp);
	return ok;
}

static bool known_unchanged(struct json_object *known, const char *source,
							long size_bytes, long mtime) {
	struct json_object *v;
	if (!json_object_object_get_ex(known, source, &v)) return false;
	char key[MAAT_INT_STR_CAP * 2];
	snprintf(key, sizeof key, "%ld:%ld", size_bytes, mtime);
	return strcmp(json_object_get_string(v), key) == 0;
}

static void scan_walk(struct db_pool *db, long watch_dir_id, struct json_object *known,
					  const char *path, bool recursive, int depth, const char *ffprobe) {
	DIR *d = opendir(path);
	if (!d) {
		log_warn("scan: cannot open %s", path);
		return;
	}

	struct dirent *e;
	while ((e = readdir(d))) {
		if (e->d_name[0] == '.') continue;

		char full[MAAT_PATH_MAX];
		if (snprintf(full, sizeof full, "%s/%s", path, e->d_name) >= (int)sizeof full) {
			continue;
		}

		struct stat st;
		if (lstat(full, &st) != 0) continue;
		if (S_ISLNK(st.st_mode)) continue;

		if (S_ISDIR(st.st_mode)) {
			if (recursive && depth < MAAT_SCAN_MAX_DEPTH) {
				scan_walk(db, watch_dir_id, known, full, recursive, depth + 1, ffprobe);
			}
			continue;
		}
		if (!S_ISREG(st.st_mode) || !is_audio(e->d_name)) continue;

		if (known_unchanged(known, full, (long)st.st_size, (long)st.st_mtime)) continue;

		if (!probe_is_audio(full)) {
			log_warn("scan: not audio content, skipping %s", full);
			continue;
		}

		char hex[SHA256_HEX_SIZE];
		if (hash_file_sha256(full, hex) != 0) {
			log_warn("scan: cannot hash %s", full);
			continue;
		}

		long id = episodes_upsert(db, watch_dir_id, full, hex, e->d_name, (long)st.st_size,
								  (long)st.st_mtime, probe_duration(ffprobe, full));
		if (id > 0) {
			log_info("queued episode: %s", full);
			transcribe_submit(db, id);
		}
	}

	closedir(d);
}

void scan_dir(struct db_pool *db, long watch_dir_id, const char *path, bool recursive) {
	struct json_object *known = episodes_known(db, watch_dir_id);
	char *ffprobe = settings_get(db, "ffprobe_bin", MAAT_FFPROBE_BIN);
	scan_walk(db, watch_dir_id, known, path, recursive, 0, ffprobe);
	free(ffprobe);
	json_object_put(known);
}

struct scan_job {
	struct db_pool *db;
	long watch_dir_id;
	char *path;
	bool recursive;
};

static void scan_job_run(void *arg) {
	struct scan_job *j = arg;
	scan_dir(j->db, j->watch_dir_id, j->path, j->recursive);
}

static void scan_job_free(void *arg) {
	struct scan_job *j = arg;
	free(j->path);
	free(j);
}

void scan_submit(struct db_pool *db, long watch_dir_id, const char *path, bool recursive) {
	struct scan_job *j = calloc(1, sizeof *j);
	if (!j) return;
	j->db = db;
	j->watch_dir_id = watch_dir_id;
	j->recursive = recursive;
	j->path = strdup(path);
	if (!j->path) {
		free(j);
		return;
	}
	pool_submit(POOL_GENERAL, scan_job_run, j, scan_job_free);
}

static void enqueue_one(long id, const char *path, bool recursive, void *ud) {
	scan_submit(ud, id, path, recursive);
}

void scan_enqueue_all(struct db_pool *db) {
	watch_dirs_each(db, enqueue_one, db);
}
