// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "feeds.h"

#include "api/respond.h"
#include "config/settings.h"
#include "core/const.h"
#include "core/util.h"
#include "db/feeds.h"
#include "rss/feed.h"
#include "rss/generate.h"
#include "vendor/civetweb/civetweb.h"

#include <json-c/json.h>
#include <stdlib.h>
#include <string.h>

static int feeds_add(struct mg_connection *conn, struct db_pool *db) {
	char body[MAAT_REQ_BODY_CAP];
	int len = mg_read(conn, body, sizeof body - 1);
	if (len <= 0) return send_err(conn, 400, "empty_body", "request body is empty");
	body[len] = '\0';

	struct json_object *root = json_tokener_parse(body);
	struct json_object *url_obj;
	int rc = 0;

	if (!root || !json_object_object_get_ex(root, "url", &url_obj) ||
		!json_object_is_type(url_obj, json_type_string)) {
		rc = send_err(conn, 400, "url_required", "missing string \"url\"");
	} else {
		const char *url = json_object_get_string(url_obj);
		if (strncmp(url, "http://", 7) != 0 && strncmp(url, "https://", 8) != 0) {
			rc = send_err(conn, 400, "bad_url", "url must be http or https");
		} else {
			long id = feeds_insert(db, url);
			if (id < 0) {
				rc = send_err(conn, 500, "internal", "could not add feed");
			} else {
				feed_submit(db, id, url);
			}
		}
	}

	json_object_put(root);
	return rc;
}

static int serve_rss(struct mg_connection *conn, struct db_pool *db, long feed_id) {
	char *cfg_base = settings_get(db, "public_base_url", NULL);
	char host_base[MAAT_LISTEN_ADDR_CAP];
	const char *base = cfg_base;
	if (!base) {
		const char *host = mg_get_header(conn, "Host");
		snprintf(host_base, sizeof host_base, "http://%s", host ? host : "localhost");
		base = host_base;
	}

	char *xml = rss_generate(db, feed_id, base);
	free(cfg_base);
	if (!xml) return send_err(conn, 404, "not_found", "unknown feed");

	int rc = send_body(conn, 200, "application/rss+xml", xml, strlen(xml));
	free(xml);
	return rc;
}

int feeds_handler(struct mg_connection *conn, void *cbdata) {
	struct db_pool *db = cbdata;
	const struct mg_request_info *ri = mg_get_request_info(conn);
	const char *tail = ri->local_uri + (sizeof ROUTE_FEEDS - 1);
	if (*tail == '/') tail++;

	if (*tail == '\0') {
		if (strcmp(ri->request_method, "POST") == 0) {
			int rc = feeds_add(conn, db);
			if (rc) return rc;
		}
		return send_rows(conn, feeds_list(db));
	}

	const char *slash = strchr(tail, '/');
	size_t n = slash ? (size_t)(slash - tail) : 0;
	char idbuf[MAAT_INT_STR_CAP];
	long id;
	if (n == 0 || n >= sizeof idbuf) return send_err(conn, 404, "not_found", "unknown feed route");
	memcpy(idbuf, tail, n);
	idbuf[n] = '\0';
	if (!maat_parse_long(idbuf, &id)) return send_err(conn, 404, "not_found", "unknown feed route");

	const char *sub = slash + 1;
	if (strcmp(sub, "rss") == 0) return serve_rss(conn, db, id);
	return send_err(conn, 404, "not_found", "unknown feed route");
}
