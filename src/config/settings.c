// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "settings.h"

#include "core/util.h"
#include "db/db.h"

#include <stdlib.h>
#include <string.h>

char *settings_get(struct db_pool *p, const char *key, const char *fallback) {
	const char *params[1] = {key};
	char *v = db_scalar(p, "SELECT value FROM settings WHERE key = $1", 1, params);
	if (v) return v;
	return fallback ? strdup(fallback) : NULL;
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
	const char *params[2] = {key, value};
	int rc = db_exec_params(p,
							"INSERT INTO settings (key, value) VALUES ($1, $2)"
							" ON CONFLICT (key) DO UPDATE SET value = EXCLUDED.value",
							2, params);
	return rc >= 0 ? 0 : -1;
}
