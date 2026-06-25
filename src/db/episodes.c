// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "episodes.h"

#include "core/const.h"
#include "core/util.h"
#include "db/db.h"

#include <json-c/json.h>
#include <stdio.h>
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

struct json_object *episodes_known(struct db_pool *db, long watch_dir_id) {
	char wid[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(wid, sizeof wid, watch_dir_id)};

	PGconn *c = db_acquire(db);
	PGresult *r = PQexecParams(
		c, "SELECT source, size_bytes, mtime FROM episodes WHERE watch_dir_id = $1",
		1, NULL, params, NULL, NULL, 0);

	struct json_object *map = json_object_new_object();
	if (PQresultStatus(r) == PGRES_TUPLES_OK) {
		int n = PQntuples(r);
		for (int i = 0; i < n; i++) {
			char val[MAAT_INT_STR_CAP * 2];
			snprintf(val, sizeof val, "%s:%s", PQgetvalue(r, i, 1), PQgetvalue(r, i, 2));
			json_object_object_add(map, PQgetvalue(r, i, 0), json_object_new_string(val));
		}
	}

	PQclear(r);
	db_release(db, c);
	return map;
}

struct json_object *episodes_list(struct db_pool *db) {
	return db_query_rows(
		db,
		"SELECT id, title, source, sha256, status, duration_s, created_at"
		" FROM episodes ORDER BY created_at DESC, id DESC");
}
