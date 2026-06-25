// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "api.h"

#include "core/const.h"
#include "db/episodes.h"
#include "db/watch_dirs.h"
#include "pipeline/pool.h"
#include "vendor/civetweb/civetweb.h"
#include "watch/scan.h"

#include <json-c/json.h>
#include <string.h>

static const char *reason(int status) {
	switch (status) {
	case 200:
		return "OK";
	case 400:
		return "Bad Request";
	case 403:
		return "Forbidden";
	case 500:
		return "Internal Server Error";
	default:
		return "Error";
	}
}

static int send_text(struct mg_connection *conn, int status, const char *ctype,
					 const char *body, size_t len) {
	mg_printf(conn,
			  "HTTP/1.1 %d %s\r\n"
			  "Content-Type: %s\r\n"
			  "Content-Length: %zu\r\n"
			  "Connection: close\r\n"
			  "\r\n",
			  status, reason(status), ctype, len);
	mg_write(conn, body, len);
	return status;
}

static int send_envelope(struct mg_connection *conn, int status, struct json_object *env) {
	const char *body = json_object_to_json_string_ext(env, JSON_C_TO_STRING_PLAIN);
	int rc = send_text(conn, status, "application/json", body, strlen(body));
	json_object_put(env);
	return rc;
}

static int send_ok(struct mg_connection *conn, struct json_object *data) {
	struct json_object *env = json_object_new_object();
	json_object_object_add(env, "ok", json_object_new_boolean(true));
	json_object_object_add(env, "data", data);
	return send_envelope(conn, 200, env);
}

static int send_err(struct mg_connection *conn, int status, const char *code,
					const char *message) {
	struct json_object *err = json_object_new_object();
	json_object_object_add(err, "code", json_object_new_string(code));
	json_object_object_add(err, "message", json_object_new_string(message));

	struct json_object *env = json_object_new_object();
	json_object_object_add(env, "ok", json_object_new_boolean(false));
	json_object_object_add(env, "error", err);
	return send_envelope(conn, status, env);
}

static int send_rows(struct mg_connection *conn, struct json_object *rows) {
	if (!rows) return send_err(conn, 500, "internal", "query failed");
	return send_ok(conn, rows);
}

static int health_handler(struct mg_connection *conn, void *cbdata) {
	(void)cbdata;
	struct json_object *data = json_object_new_object();
	json_object_object_add(data, "version", json_object_new_string(MAAT_VERSION));
	return send_ok(conn, data);
}

static int episodes_handler(struct mg_connection *conn, void *cbdata) {
	return send_rows(conn, episodes_list(cbdata));
}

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
			pool_submit_scan(id, resolved, true);
		}
	}

	json_object_put(root);
	return rc;
}

static int watch_dirs_handler(struct mg_connection *conn, void *cbdata) {
	struct db_pool *db = cbdata;
	const struct mg_request_info *ri = mg_get_request_info(conn);

	if (strcmp(ri->request_method, "POST") == 0) {
		int rc = watch_dirs_add(conn, db);
		if (rc) return rc;
	}

	return send_rows(conn, watch_dirs_list(db));
}

void api_register(struct mg_context *ctx, struct db_pool *db) {
	mg_set_request_handler(ctx, "/api/v1/health", health_handler, NULL);
	mg_set_request_handler(ctx, "/api/v1/episodes", episodes_handler, db);
	mg_set_request_handler(ctx, "/api/v1/watch_dirs", watch_dirs_handler, db);
}
