// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "watch_dirs.h"

#include "db/db.h"

#include <stdlib.h>
#include <string.h>

long watch_dirs_insert(struct db_pool *db, const char *path) {
	PGconn *c = db_acquire(db);

	const char *params[1] = {path};
	PGresult *r = PQexecParams(
		c,
		"INSERT INTO watch_dirs (path) VALUES ($1)"
		" ON CONFLICT (path) DO UPDATE SET path = EXCLUDED.path RETURNING id",
		1, NULL, params, NULL, NULL, 0);

	long id = -1;
	if (PQresultStatus(r) == PGRES_TUPLES_OK && PQntuples(r) == 1) {
		id = atol(PQgetvalue(r, 0, 0));
	}

	PQclear(r);
	db_release(db, c);
	return id;
}

int watch_dirs_each(struct db_pool *db, watch_dir_fn fn, void *ud) {
	PGconn *c = db_acquire(db);

	PGresult *r = PQexec(c, "SELECT id, path, recursive FROM watch_dirs ORDER BY id");
	int rc = -1;
	if (PQresultStatus(r) == PGRES_TUPLES_OK) {
		int n = PQntuples(r);
		for (int i = 0; i < n; i++) {
			fn(atol(PQgetvalue(r, i, 0)), PQgetvalue(r, i, 1),
			   strcmp(PQgetvalue(r, i, 2), "t") == 0, ud);
		}
		rc = n;
	}

	PQclear(r);
	db_release(db, c);
	return rc;
}

struct json_object *watch_dirs_list(struct db_pool *db) {
	return db_query_rows(
		db, "SELECT id, path, recursive, ad_mode, added_at FROM watch_dirs ORDER BY id");
}
