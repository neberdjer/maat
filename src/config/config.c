// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "config.h"

#include "core/const.h"
#include "core/paths.h"
#include "core/util.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static struct config g_cfg;

static bool bind_is_loopback(const char *bind) {
	if (!bind) return false;
	return strncmp(bind, "127.", 4) == 0 || strcmp(bind, "::1") == 0 ||
		   strcmp(bind, "localhost") == 0;
}

static char *env_dup(const char *name, const char *fallback) {
	const char *v = getenv(name);
	if (!v || !v[0]) v = fallback;
	return v ? strdup(v) : NULL;
}

char *config_resolve_secret(const char *env_name) {
	return env_name && env_name[0] ? env_dup(env_name, NULL) : NULL;
}

const char *config_load(void) {
	g_cfg.database_url = env_dup("DATABASE_URL", NULL);
	g_cfg.bind = env_dup("MAAT_BIND", MAAT_DEFAULT_BIND);
	g_cfg.data_dir = env_dup("MAAT_DATA_DIR", paths_default_data_dir());
	g_cfg.public_dir = env_dup("MAAT_PUBLIC_DIR", paths_default_public_dir());
	g_cfg.allowed_roots = env_dup("MAAT_ALLOWED_ROOTS", NULL);
	g_cfg.api_token = env_dup("MAAT_API_TOKEN", NULL);

	g_cfg.cuts_dir = env_dup("MAAT_CUTS_DIR", NULL);
	if (!g_cfg.cuts_dir && g_cfg.data_dir) {
		char buf[MAAT_PATH_MAX];
		if (paths_join(buf, sizeof buf, g_cfg.data_dir, MAAT_CUTS_SUBDIR) == 0) {
			g_cfg.cuts_dir = strdup(buf);
		}
	}

	long n;
	g_cfg.port = MAAT_DEFAULT_PORT;
	if (maat_parse_long(getenv("MAAT_PORT"), &n) && n > 0 && n <= MAAT_PORT_MAX) {
		g_cfg.port = (int)n;
	}

	g_cfg.pool_size = MAAT_DB_POOL_SIZE;
	if (maat_parse_long(getenv("MAAT_DB_POOL_SIZE"), &n) && n >= 1 && n <= MAAT_DB_POOL_MAX) {
		g_cfg.pool_size = (int)n;
	}

	const char *dbg = getenv("MAAT_DEBUG");
	g_cfg.debug = dbg && dbg[0] && strcmp(dbg, "0") != 0;
	g_cfg.color = isatty(STDERR_FILENO) && getenv("NO_COLOR") == NULL;

	if (!g_cfg.database_url) return "DATABASE_URL is required";
	if (!g_cfg.bind || !g_cfg.data_dir || !g_cfg.public_dir) {
		return "out of memory loading configuration";
	}
	if (!bind_is_loopback(g_cfg.bind) && (!g_cfg.api_token || !g_cfg.api_token[0])) {
		return "MAAT_API_TOKEN is required when MAAT_BIND is not a loopback address";
	}
	return NULL;
}

const struct config *config(void) {
	return &g_cfg;
}

void config_free(void) {
	free(g_cfg.database_url);
	free(g_cfg.bind);
	free(g_cfg.data_dir);
	free(g_cfg.public_dir);
	free(g_cfg.cuts_dir);
	free(g_cfg.allowed_roots);
	free(g_cfg.api_token);
	g_cfg = (struct config){0};
}
