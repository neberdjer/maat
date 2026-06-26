// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "feeds.h"

#include "core/const.h"
#include "core/util.h"
#include "db/db.h"

#include <stdlib.h>

long feeds_insert(struct db_pool *db, const char *source_url) {
	const char *params[1] = {source_url};
	char *id = db_scalar(
		db,
		"INSERT INTO feeds (source_url) VALUES ($1)"
		" ON CONFLICT (source_url) DO UPDATE SET source_url = EXCLUDED.source_url RETURNING id",
		1, params);

	long out = id ? atol(id) : -1;
	free(id);
	return out;
}

int feeds_each(struct db_pool *db, feed_fn fn, void *ud) {
	PGconn *c = db_acquire(db);
	PGresult *r = PQexec(c, "SELECT id, source_url FROM feeds ORDER BY id");

	int rc = -1;
	if (PQresultStatus(r) == PGRES_TUPLES_OK) {
		int n = PQntuples(r);
		for (int i = 0; i < n; i++)
			fn(atol(PQgetvalue(r, i, 0)), PQgetvalue(r, i, 1), ud);
		rc = n;
	}

	PQclear(r);
	db_release(db, c);
	return rc;
}

int feeds_token_ok(struct db_pool *db, long feed_id, const char *token) {
	char fid[MAAT_INT_STR_CAP];
	const char *params[2] = {maat_ltoa(fid, sizeof fid, feed_id), token};
	char *v = db_scalar(db, "SELECT 1 FROM feeds WHERE id = $1 AND token = $2", 2, params);
	int ok = v != NULL;
	free(v);
	return ok;
}

struct json_object *feeds_list(struct db_pool *db) {
	return db_query_rows(
		db,
		"SELECT id, source_url, title, ad_mode, llm_profile, token, added_at FROM feeds ORDER BY id");
}
