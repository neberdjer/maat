// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "watch_dirs.h"

#include "api/auth.h"
#include "api/respond.h"
#include "core/const.h"
#include "db/watch_dirs.h"
#include "vendor/civetweb/civetweb.h"
#include "watch/scan.h"

#include <json-c/json.h>
#include <string.h>

static int watch_dirs_add(struct mg_connection *conn, struct db_pool *db) {
	char body[MAAT_REQ_BODY_CAP];
	int len = mg_read(conn, body, sizeof body - 1);
	if (len <= 0) return send_err(conn, 400, "empty_body", "request body is empty");
	body[len] = '\0';

	struct json_object *root = json_tokener_parse(body);
	struct json_object *path_obj;
	char resolved[MAAT_PATH_MAX];
	int rc = 0;

	if (!root || !json_object_object_get_ex(root, "path", &path_obj) ||
		!json_object_is_type(path_obj, json_type_string)) {
		rc = send_err(conn, 400, "path_required", "missing string \"path\"");
	} else if (!scan_path_ok(json_object_get_string(path_obj), resolved, sizeof resolved)) {
		rc = send_err(conn, 403, "path_not_allowed", "path not allowed");
	} else {
		long id = watch_dirs_insert(db, resolved);
		if (id < 0) {
			rc = send_err(conn, 500, "internal", "could not add watch dir");
		} else {
			scan_submit(db, id, resolved, true);
		}
	}

	json_object_put(root);
	return rc;
}

int watch_dirs_handler(struct mg_connection *conn, void *cbdata) {
	struct db_pool *db = cbdata;
	const struct mg_request_info *ri = mg_get_request_info(conn);

	if (!auth_admin(conn)) return send_err(conn, 401, "unauthorized", "admin token required");

	if (strcmp(ri->request_method, "POST") == 0) {
		int rc = watch_dirs_add(conn, db);
		if (rc) return rc;
	}

	return send_rows(conn, watch_dirs_list(db));
}
