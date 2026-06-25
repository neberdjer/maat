// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#define _XOPEN_SOURCE 700

#include "scan.h"

#include "config/config.h"
#include "core/const.h"
#include "core/log.h"
#include "db/episodes.h"
#include "db/watch_dirs.h"
#include "hash/hash.h"
#include "pipeline/pool.h"
#include "vendor/sha256/sha256.h"

#include <dirent.h>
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

void scan_dir(struct db_pool *db, long watch_dir_id, const char *path, bool recursive) {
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
		if (stat(full, &st) != 0) continue;

		if (S_ISDIR(st.st_mode)) {
			if (recursive) scan_dir(db, watch_dir_id, full, recursive);
			continue;
		}
		if (!S_ISREG(st.st_mode) || !is_audio(e->d_name)) continue;

		if (episodes_unchanged(db, full, (long)st.st_size, (long)st.st_mtime)) continue;

		char hex[SHA256_HEX_SIZE];
		if (hash_file_sha256(full, hex) != 0) {
			log_warn("scan: cannot hash %s", full);
			continue;
		}

		if (episodes_insert_pending(db, watch_dir_id, full, hex, e->d_name,
									(long)st.st_size, (long)st.st_mtime) == 1) {
			log_info("new episode: %s", full);
		}
	}

	closedir(d);
}

static void enqueue_one(long id, const char *path, bool recursive, void *ud) {
	(void)ud;
	pool_submit_scan(id, path, recursive);
}

void scan_enqueue_all(struct db_pool *db) {
	watch_dirs_each(db, enqueue_one, db);
}
