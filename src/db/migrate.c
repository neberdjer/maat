// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "db.h"

#include "core/log.h"
#include "core/util.h"
#include "db/migrations.h"

#include <stdlib.h>

static int applied_version(PGconn *c) {
	PGresult *r = PQexec(c, "SELECT COALESCE(MAX(version), 0) FROM schema_migrations");
	if (PQresultStatus(r) != PGRES_TUPLES_OK) {
		PQclear(r);
		return -1;
	}
	int v = atoi(PQgetvalue(r, 0, 0));
	PQclear(r);
	return v;
}

int db_migrate(struct db_pool *p) {
	PGconn *c = db_acquire(p);

	int rc = -1;
	if (db_exec(c, "CREATE TABLE IF NOT EXISTS schema_migrations ("
				   "  version INTEGER PRIMARY KEY,"
				   "  applied_at TIMESTAMPTZ NOT NULL DEFAULT now())") != 0) {
		goto done;
	}

	int current = applied_version(c);
	if (current < 0) goto done;

	int applied = 0;
	for (int i = 0; i < MIGRATIONS_COUNT; i++) {
		if (MIGRATIONS[i].version <= current) continue;

		char *sql = NULL;
		if (maat_xasprintf(&sql,
						   "%s;\nINSERT INTO schema_migrations (version) VALUES (%d);",
						   MIGRATIONS[i].sql, MIGRATIONS[i].version) < 0) {
			goto done;
		}
		int e = db_exec(c, sql);
		free(sql);
		if (e != 0) goto done;

		log_info("applied migration %d", MIGRATIONS[i].version);
		applied++;
	}

	if (applied == 0) log_debug("database schema up to date (version %d)", current);
	rc = 0;

done:
	db_release(p, c);
	return rc;
}
