// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#define _XOPEN_SOURCE 700

#include <signal.h>
#include <stdlib.h>

#include "config/config.h"
#include "config/dotenv.h"
#include "core/const.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/util.h"
#include "db/db.h"
#include "http/server.h"
#include "watch/scan.h"

int main(void) {
	const char *env_file = getenv("MAAT_ENV_FILE");
	dotenv_load(env_file && env_file[0] ? env_file : MAAT_ENV_FILE_DEFAULT);

	const char *err = config_load();
	if (err) die("%s", err);

	const struct config *cfg = config();
	log_init(false, cfg->debug, cfg->color);
	maat_ignore_signal(SIGPIPE);

	if (paths_mkdir_p(cfg->data_dir) != 0) {
		die("failed to create data dir: %s", cfg->data_dir);
	}

	log_info("maat %s starting", MAAT_VERSION);
	log_info("data dir: %s", cfg->data_dir);

	struct db_pool *db = db_pool_open(cfg->database_url, cfg->pool_size);
	if (!db) die("could not connect to database");
	if (db_migrate(db) != 0) die("database migration failed");
	log_info("database ready");

	scan_all(db);

	int rc = http_serve(db);

	db_pool_close(db);
	config_free();
	return rc == 0 ? 0 : 1;
}
