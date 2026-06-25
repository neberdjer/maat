// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#define _XOPEN_SOURCE 700

#include "server.h"

#include "config/config.h"
#include "core/const.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/util.h"
#include "vendor/civetweb/civetweb.h"

#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static volatile sig_atomic_t g_stop;

static void on_signal(int sig) {
	(void)sig;
	g_stop = 1;
}

static int health_handler(struct mg_connection *conn, void *cbdata) {
	(void)cbdata;
	char body[128];
	int n = snprintf(body, sizeof body, "{\"status\":\"ok\",\"version\":\"%s\"}\n", MAAT_VERSION);
	mg_printf(conn,
			  "HTTP/1.1 200 OK\r\n"
			  "Content-Type: application/json\r\n"
			  "Content-Length: %d\r\n"
			  "Connection: close\r\n"
			  "\r\n%s",
			  n, body);
	return 200;
}

static int root_handler(struct mg_connection *conn, void *cbdata) {
	const char *docroot = cbdata;
	const struct mg_request_info *ri = mg_get_request_info(conn);
	if (ri->local_uri && strcmp(ri->local_uri, "/") == 0) {
		char path[MAAT_PATH_MAX];
		if (snprintf(path, sizeof path, "%s/%s", docroot, MAAT_INDEX_FILE) < (int)sizeof path) {
			mg_send_mime_file(conn, path, "text/html");
			return 200;
		}
	}
	return 0;
}

int http_serve(const struct config *cfg, struct db_pool *db) {
	(void)db;

	const char *docroot = paths_public_dir();

	char ports[256];
	snprintf(ports, sizeof ports, "%s:%d", cfg->bind, cfg->port);

	char threads[16];
	snprintf(threads, sizeof threads, "%d", MAAT_HTTP_THREADS);

	mg_init_library(0);

	const char *options[] = {
		"document_root",
		docroot,
		"listening_ports",
		ports,
		"num_threads",
		threads,
		"enable_directory_listing",
		"no",
		NULL,
	};

	struct mg_callbacks callbacks;
	memset(&callbacks, 0, sizeof callbacks);

	struct mg_context *ctx = mg_start(&callbacks, NULL, options);
	if (!ctx) {
		mg_exit_library();
		log_error("failed to start http server on %s", ports);
		return -1;
	}

	mg_set_request_handler(ctx, "/api/v1/health", health_handler, NULL);
	mg_set_request_handler(ctx, "/", root_handler, (void *)docroot);

	maat_install_signal_handler(SIGINT, on_signal);
	maat_install_signal_handler(SIGTERM, on_signal);

	log_info("listening on http://%s (web root %s)", ports, docroot);

	while (!g_stop)
		sleep(1);

	log_info("shutting down");
	mg_stop(ctx);
	mg_exit_library();
	return 0;
}
