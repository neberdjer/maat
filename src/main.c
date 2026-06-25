// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include <curl/curl.h>
#include <signal.h>
#include <stdlib.h>

#include "audio/cut.h"
#include "config/config.h"
#include "config/dotenv.h"
#include "config/settings.h"
#include "core/const.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/util.h"
#include "db/db.h"
#include "http/server.h"
#include "llm/detect.h"
#include "pipeline/pool.h"
#include "pipeline/scheduler.h"
#include "transcribe/whisper.h"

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

	curl_global_init(CURL_GLOBAL_DEFAULT);

	struct db_pool *db = db_pool_open(cfg->database_url, cfg->pool_size);
	if (!db) die("could not connect to database");
	if (db_migrate(db) != 0) die("database migration failed");
	log_info("database ready");

	int workers = (int)settings_get_int(db, "worker_count", MAAT_WORKERS);
	if (pool_start(workers) != 0) die("could not start worker pool");
	transcribe_enqueue_pending(db);
	detect_enqueue_pending(db);
	cut_enqueue_pending(db);
	if (scheduler_start(db) != 0) die("could not start scan scheduler");

	int rc = http_serve(db);

	scheduler_stop();
	pool_stop();
	db_pool_close(db);
	curl_global_cleanup();
	config_free();
	return rc == 0 ? 0 : 1;
}
