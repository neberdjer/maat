// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#define _XOPEN_SOURCE 700

#include "settings.h"

#include "core/util.h"
#include "db/db.h"

#include <stdlib.h>
#include <string.h>

char *settings_get(struct db_pool *p, const char *key, const char *fallback) {
	PGconn *c = db_acquire(p);

	const char *params[1] = {key};
	PGresult *r = PQexecParams(c, "SELECT value FROM settings WHERE key = $1",
							   1, NULL, params, NULL, NULL, 0);

	char *out = NULL;
	if (PQresultStatus(r) == PGRES_TUPLES_OK && PQntuples(r) == 1) {
		out = strdup(PQgetvalue(r, 0, 0));
	} else if (fallback) {
		out = strdup(fallback);
	}

	PQclear(r);
	db_release(p, c);
	return out;
}

long settings_get_int(struct db_pool *p, const char *key, long fallback) {
	char *v = settings_get(p, key, NULL);
	if (!v) return fallback;

	long n;
	bool ok = maat_parse_long(v, &n);
	free(v);
	return ok ? n : fallback;
}

int settings_set(struct db_pool *p, const char *key, const char *value) {
	PGconn *c = db_acquire(p);

	const char *params[2] = {key, value};
	PGresult *r = PQexecParams(c,
							   "INSERT INTO settings (key, value) VALUES ($1, $2)"
							   " ON CONFLICT (key) DO UPDATE SET value = EXCLUDED.value",
							   2, NULL, params, NULL, NULL, 0);

	int rc = PQresultStatus(r) == PGRES_COMMAND_OK ? 0 : -1;
	PQclear(r);
	db_release(p, c);
	return rc;
}
