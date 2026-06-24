// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#define _XOPEN_SOURCE 700

#include "config.h"

#include "core/const.h"
#include "core/paths.h"
#include "core/util.h"

#include <stdlib.h>
#include <string.h>

static char *env_dup(const char *name, const char *fallback) {
	const char *v = getenv(name);
	if (!v || !v[0]) v = fallback;
	return v ? strdup(v) : NULL;
}

const char *config_load_env(struct config *cfg) {
	cfg->database_url = env_dup("DATABASE_URL", NULL);
	cfg->bind = env_dup("MAAT_BIND", MAAT_DEFAULT_BIND);
	cfg->data_dir = strdup(paths_data_dir());

	long n;
	cfg->port = MAAT_DEFAULT_PORT;
	if (maat_parse_long(getenv("MAAT_PORT"), &n) && n > 0 && n <= 65535) {
		cfg->port = (int)n;
	}

	cfg->pool_size = MAAT_DB_POOL_SIZE;
	if (maat_parse_long(getenv("MAAT_DB_POOL_SIZE"), &n) && n >= 1 && n <= MAAT_DB_POOL_MAX) {
		cfg->pool_size = (int)n;
	}

	const char *dbg = getenv("MAAT_DEBUG");
	cfg->debug = dbg && dbg[0] && strcmp(dbg, "0") != 0;

	if (!cfg->database_url) return "DATABASE_URL is required";
	if (!cfg->bind || !cfg->data_dir) return "out of memory loading configuration";
	return NULL;
}

void config_free(struct config *cfg) {
	free(cfg->database_url);
	free(cfg->bind);
	free(cfg->data_dir);
}
