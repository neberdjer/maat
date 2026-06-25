// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "episodes.h"

#include "api/respond.h"
#include "core/const.h"
#include "core/util.h"
#include "db/episodes.h"
#include "vendor/civetweb/civetweb.h"

#include <stdlib.h>
#include <string.h>

static int serve_audio(struct mg_connection *conn, struct db_pool *db, long id) {
	char *path = episodes_audio_path(db, id);
	if (!path) return send_err(conn, 404, "not_found", "no audio for episode");
	mg_send_mime_file(conn, path, NULL);
	free(path);
	return 200;
}

int episodes_handler(struct mg_connection *conn, void *cbdata) {
	struct db_pool *db = cbdata;
	const char *tail = mg_get_request_info(conn)->local_uri + (sizeof ROUTE_EPISODES - 1);
	if (*tail == '/') tail++;
	if (*tail == '\0') return send_rows(conn, episodes_list(db));

	const char *slash = strchr(tail, '/');
	size_t n = slash ? (size_t)(slash - tail) : 0;
	char idbuf[MAAT_INT_STR_CAP];
	long id;
	if (n == 0 || n >= sizeof idbuf) return send_err(conn, 404, "not_found", "unknown episode route");
	memcpy(idbuf, tail, n);
	idbuf[n] = '\0';
	if (!maat_parse_long(idbuf, &id)) return send_err(conn, 404, "not_found", "unknown episode route");

	const char *sub = slash + 1;
	if (strcmp(sub, "audio") == 0) return serve_audio(conn, db, id);
	return send_err(conn, 404, "not_found", "unknown episode route");
}
