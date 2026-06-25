// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "episodes.h"

#include "core/const.h"
#include "core/util.h"
#include "db/db.h"

#include <stdlib.h>

int episodes_insert_pending(struct db_pool *db, long watch_dir_id, const char *source,
							const char *sha256, const char *title, long size_bytes, long mtime) {
	char wid[MAAT_INT_STR_CAP], sz[MAAT_INT_STR_CAP], mt[MAAT_INT_STR_CAP];
	const char *params[6] = {maat_ltoa(wid, sizeof wid, watch_dir_id), source, sha256,
							 title, maat_ltoa(sz, sizeof sz, size_bytes),
							 maat_ltoa(mt, sizeof mt, mtime)};

	int rc = db_exec_params(
		db,
		"INSERT INTO episodes (watch_dir_id, source, sha256, title, size_bytes, mtime)"
		" VALUES ($1, $2, $3, $4, $5, $6) ON CONFLICT (sha256) DO NOTHING",
		6, params);

	return rc < 0 ? -1 : (rc > 0 ? 1 : 0);
}

bool episodes_unchanged(struct db_pool *db, const char *source, long size_bytes, long mtime) {
	char sz[MAAT_INT_STR_CAP], mt[MAAT_INT_STR_CAP];
	const char *params[3] = {source, maat_ltoa(sz, sizeof sz, size_bytes),
							 maat_ltoa(mt, sizeof mt, mtime)};

	char *v = db_scalar(
		db, "SELECT 1 FROM episodes WHERE source = $1 AND size_bytes = $2 AND mtime = $3",
		3, params);

	bool ok = v != NULL;
	free(v);
	return ok;
}

struct json_object *episodes_list(struct db_pool *db) {
	return db_query_rows(
		db,
		"SELECT id, title, source, sha256, status, duration_s, created_at"
		" FROM episodes ORDER BY created_at DESC, id DESC");
}
