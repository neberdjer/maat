// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "llm_profiles.h"

#include "config/config.h"
#include "core/const.h"
#include "core/util.h"
#include "db/db.h"
#include "llm/provider.h"

#include <stdlib.h>
#include <string.h>

static char *dup_col(PGresult *r, int row, int col) {
	if (PQgetisnull(r, row, col)) return NULL;
	const char *v = PQgetvalue(r, row, col);
	return v[0] ? strdup(v) : NULL;
}

struct llm_profile *llm_profiles_resolve(struct db_pool *db, long episode_id) {
	char eid[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(eid, sizeof eid, episode_id)};

	PGconn *c = db_acquire(db);
	PGresult *r = PQexecParams(
		c,
		"SELECT lp.name, lp.provider, lp.model, lp.base_url, lp.api_key_env"
		" FROM episodes e"
		" LEFT JOIN watch_dirs w ON w.id = e.watch_dir_id"
		" JOIN llm_profiles lp ON lp.name = COALESCE(w.llm_profile,"
		"   (SELECT value FROM settings WHERE key = 'llm_profile'))"
		" WHERE e.id = $1",
		1, NULL, params, NULL, NULL, 0);

	struct llm_profile *p = NULL;
	if (PQresultStatus(r) == PGRES_TUPLES_OK && PQntuples(r) >= 1) {
		p = calloc(1, sizeof *p);
		if (p) {
			p->name = dup_col(r, 0, 0);
			p->provider = dup_col(r, 0, 1);
			p->model = dup_col(r, 0, 2);
			p->base_url = dup_col(r, 0, 3);
			char *key_env = dup_col(r, 0, 4);
			p->api_key = config_resolve_secret(key_env);
			free(key_env);
		}
	}

	PQclear(r);
	db_release(db, c);
	return p;
}

void llm_profile_free(struct llm_profile *p) {
	if (!p) return;
	free(p->name);
	free(p->provider);
	free(p->model);
	free(p->base_url);
	free(p->api_key);
	free(p);
}
