// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#define _XOPEN_SOURCE 700

#include <signal.h>

#include "config/config.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/util.h"
#include "db/db.h"

#ifndef MAAT_VERSION
#define MAAT_VERSION "0.1.0"
#endif

int main(void) {
	struct config cfg;
	const char *err = config_load_env(&cfg);
	if (err) {
		config_free(&cfg);
		die("%s", err);
	}

	log_init(false, cfg.debug);
	maat_ignore_signal(SIGPIPE);

	if (paths_mkdir_p(cfg.data_dir) != 0) {
		die("failed to create data dir: %s", cfg.data_dir);
	}

	log_info("maat %s starting", MAAT_VERSION);
	log_info("data dir: %s", cfg.data_dir);

	struct db_pool *db = db_pool_open(cfg.database_url, cfg.pool_size);
	if (!db) die("could not connect to database");
	if (db_migrate(db) != 0) die("database migration failed");
	log_info("database ready");

	log_warn("server not yet implemented");

	db_pool_close(db);
	config_free(&cfg);
	return 0;
}
