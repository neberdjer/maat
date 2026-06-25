// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "episodes.h"

#include "core/const.h"
#include "db/db.h"

#include <stdio.h>
#include <stdlib.h>

int episodes_insert_pending(struct db_pool *db, long watch_dir_id, const char *source,
							const char *sha256, const char *title, long size_bytes, long mtime) {
	PGconn *c = db_acquire(db);

	char wid[MAAT_INT_STR_CAP], sz[MAAT_INT_STR_CAP], mt[MAAT_INT_STR_CAP];
	snprintf(wid, sizeof wid, "%ld", watch_dir_id);
	snprintf(sz, sizeof sz, "%ld", size_bytes);
	snprintf(mt, sizeof mt, "%ld", mtime);
	const char *params[6] = {wid, source, sha256, title, sz, mt};

	PGresult *r = PQexecParams(
		c,
		"INSERT INTO episodes (watch_dir_id, source, sha256, title, size_bytes, mtime)"
		" VALUES ($1, $2, $3, $4, $5, $6) ON CONFLICT (sha256) DO NOTHING",
		6, NULL, params, NULL, NULL, 0);

	int rc = -1;
	if (PQresultStatus(r) == PGRES_COMMAND_OK) rc = atoi(PQcmdTuples(r)) > 0 ? 1 : 0;

	PQclear(r);
	db_release(db, c);
	return rc;
}

bool episodes_unchanged(struct db_pool *db, const char *source, long size_bytes, long mtime) {
	PGconn *c = db_acquire(db);

	char sz[MAAT_INT_STR_CAP], mt[MAAT_INT_STR_CAP];
	snprintf(sz, sizeof sz, "%ld", size_bytes);
	snprintf(mt, sizeof mt, "%ld", mtime);
	const char *params[3] = {source, sz, mt};

	PGresult *r = PQexecParams(
		c, "SELECT 1 FROM episodes WHERE source = $1 AND size_bytes = $2 AND mtime = $3",
		3, NULL, params, NULL, NULL, 0);

	bool ok = PQresultStatus(r) == PGRES_TUPLES_OK && PQntuples(r) == 1;

	PQclear(r);
	db_release(db, c);
	return ok;
}

struct json_object *episodes_list(struct db_pool *db) {
	return db_query_rows(
		db,
		"SELECT id, title, source, sha256, status, duration_s, created_at"
		" FROM episodes ORDER BY created_at DESC, id DESC");
}
