// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "respond.h"

#include "core/const.h"
#include "core/util.h"
#include "vendor/civetweb/civetweb.h"

#include <json-c/json.h>
#include <stdbool.h>
#include <string.h>

bool api_path_id_sub(const char *tail, long *id, const char **sub) {
	const char *slash = strchr(tail, '/');
	size_t n = slash ? (size_t)(slash - tail) : strlen(tail);
	char idbuf[MAAT_INT_STR_CAP];
	if (n == 0 || n >= sizeof idbuf) return false;
	memcpy(idbuf, tail, n);
	idbuf[n] = '\0';
	if (!maat_parse_long(idbuf, id)) return false;
	*sub = slash ? slash + 1 : tail + n;
	return true;
}

static const char *reason(int status) {
	switch (status) {
	case 200:
		return "OK";
	case 400:
		return "Bad Request";
	case 401:
		return "Unauthorized";
	case 403:
		return "Forbidden";
	case 404:
		return "Not Found";
	case 405:
		return "Method Not Allowed";
	case 409:
		return "Conflict";
	case 500:
		return "Internal Server Error";
	default:
		return "Error";
	}
}

int send_body(struct mg_connection *conn, int status, const char *ctype, const char *body,
			  size_t len) {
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
	int rc = send_body(conn, status, "application/json", body, strlen(body));
	json_object_put(env);
	return rc;
}

int send_ok(struct mg_connection *conn, struct json_object *data) {
	struct json_object *env = json_object_new_object();
	json_object_object_add(env, "ok", json_object_new_boolean(true));
	json_object_object_add(env, "data", data);
	return send_envelope(conn, 200, env);
}

int send_err(struct mg_connection *conn, int status, const char *code, const char *message) {
	struct json_object *err = json_object_new_object();
	json_object_object_add(err, "code", json_object_new_string(code));
	json_object_object_add(err, "message", json_object_new_string(message));

	struct json_object *env = json_object_new_object();
	json_object_object_add(env, "ok", json_object_new_boolean(false));
	json_object_object_add(env, "error", err);
	return send_envelope(conn, status, env);
}

int send_rows(struct mg_connection *conn, struct json_object *rows) {
	if (!rows) return send_err(conn, 500, "internal", "query failed");
	return send_ok(conn, rows);
}
