// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "episodes.h"

#include "api/auth.h"
#include "api/respond.h"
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
	if (*tail == '\0') {
		if (!auth_admin(conn)) return send_err(conn, 401, "unauthorized", "admin token required");
		return send_rows(conn, episodes_list(db));
	}

	long id;
	const char *sub;
	if (!api_path_id_sub(tail, &id, &sub) || strcmp(sub, "audio") != 0)
		return send_err(conn, 404, "not_found", "unknown episode route");

	if (!auth_feed(conn, db, id, episodes_feed_token_ok))
		return send_err(conn, 401, "unauthorized", "feed token required");
	return serve_audio(conn, db, id);
}
