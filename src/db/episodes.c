// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "episodes.h"

#include "core/const.h"
#include "db/db.h"

#include <stdio.h>
#include <stdlib.h>

int episodes_insert_pending(struct db_pool *db, long watch_dir_id,
							const char *source, const char *sha256, const char *title) {
	PGconn *c = db_acquire(db);

	char wid[MAAT_INT_STR_CAP];
	snprintf(wid, sizeof wid, "%ld", watch_dir_id);
	const char *params[4] = {wid, source, sha256, title};

	PGresult *r = PQexecParams(
		c,
		"INSERT INTO episodes (watch_dir_id, source, sha256, title)"
		" VALUES ($1, $2, $3, $4) ON CONFLICT (sha256) DO NOTHING",
		4, NULL, params, NULL, NULL, 0);

	int rc = -1;
	if (PQresultStatus(r) == PGRES_COMMAND_OK) rc = atoi(PQcmdTuples(r)) > 0 ? 1 : 0;

	PQclear(r);
	db_release(db, c);
	return rc;
}

struct json_object *episodes_list(struct db_pool *db) {
	return db_query_rows(
		db,
		"SELECT id, title, source, sha256, status, duration_s, created_at"
		" FROM episodes ORDER BY created_at DESC, id DESC");
}
