// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "episodes.h"

#include "api/auth.h"
#include "api/respond.h"
#include "audio/cut.h"
#include "core/const.h"
#include "core/util.h"
#include "db/episodes.h"
#include "db/segments.h"
#include "db/transcripts.h"
#include "vendor/civetweb/civetweb.h"

#include <json-c/json.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int serve_audio(struct mg_connection *conn, struct db_pool *db, long id) {
	char *path = episodes_audio_path(db, id);
	if (!path) return send_err(conn, 404, "not_found", "no audio for episode");
	mg_send_mime_file(conn, path, NULL);
	free(path);
	return 200;
}

static int serve_detail(struct mg_connection *conn, struct db_pool *db, long id) {
	struct json_object *episode = episodes_get(db, id);
	if (!episode) return send_err(conn, 404, "not_found", "unknown episode");

	struct json_object *detail = json_object_new_object();
	json_object_object_add(detail, "episode", episode);

	struct json_object *segs = segments_list(db, id);
	json_object_object_add(detail, "segments", segs ? segs : json_object_new_array());

	char *before = transcripts_text(db, id, "before");
	char *after = transcripts_text(db, id, "after");
	json_object_object_add(detail, "transcript_before",
						   before ? json_object_new_string(before) : NULL);
	json_object_object_add(detail, "transcript_after", after ? json_object_new_string(after) : NULL);
	free(before);
	free(after);

	return send_ok(conn, detail);
}

static int do_recut(struct mg_connection *conn, struct db_pool *db, long id) {
	if (!episodes_request_recut(db, id))
		return send_err(conn, 409, "not_recuttable", "episode is not done; cannot re-cut");
	cut_submit(db, id);

	struct json_object *o = json_object_new_object();
	json_object_object_add(o, "status", json_object_new_string("processing"));
	return send_ok(conn, o);
}

static int edit_segment(struct mg_connection *conn, struct db_pool *db, long ep_id, long seg_id) {
	char body[MAAT_REQ_BODY_CAP];
	int len = mg_read(conn, body, sizeof body - 1);
	if (len <= 0) return send_err(conn, 400, "empty_body", "request body is empty");
	body[len] = '\0';

	struct json_object *root = json_tokener_parse(body);
	if (!root || !json_object_is_type(root, json_type_object)) {
		json_object_put(root);
		return send_err(conn, 400, "bad_body", "expected a json object");
	}

	const char *fp = NULL, *start = NULL, *end = NULL, *action = NULL;
	char startbuf[MAAT_INT_STR_CAP], endbuf[MAAT_INT_STR_CAP];
	struct json_object *v;
	int rc = 0;

	if (json_object_object_get_ex(root, "false_positive", &v) &&
		json_object_is_type(v, json_type_boolean))
		fp = json_object_get_boolean(v) ? "true" : "false";
	if (json_object_object_get_ex(root, "start_s", &v) && json_object_is_type(v, json_type_double)) {
		snprintf(startbuf, sizeof startbuf, "%.3f", json_object_get_double(v));
		start = startbuf;
	}
	if (json_object_object_get_ex(root, "end_s", &v) && json_object_is_type(v, json_type_double)) {
		snprintf(endbuf, sizeof endbuf, "%.3f", json_object_get_double(v));
		end = endbuf;
	}
	if (json_object_object_get_ex(root, "action", &v) && json_object_is_type(v, json_type_string)) {
		action = json_object_get_string(v);
		if (strcmp(action, "removed") != 0 && strcmp(action, "kept") != 0 &&
			strcmp(action, "marker") != 0)
			rc = send_err(conn, 400, "bad_action", "action must be removed, kept or marker");
	}

	if (!rc) {
		int n = segments_update(db, seg_id, ep_id, fp, start, end, action);
		rc = n > 0 ? send_rows(conn, segments_list(db, ep_id))
				   : send_err(conn, 404, "not_found", "segment not found");
	}

	json_object_put(root);
	return rc;
}

int episodes_handler(struct mg_connection *conn, void *cbdata) {
	struct db_pool *db = cbdata;
	const struct mg_request_info *ri = mg_get_request_info(conn);
	const char *method = ri->request_method;
	const char *tail = ri->local_uri + (sizeof ROUTE_EPISODES - 1);
	if (*tail == '/') tail++;

	if (*tail == '\0') {
		if (!auth_admin(conn)) return send_err(conn, 401, "unauthorized", "admin token required");
		return send_rows(conn, episodes_list(db));
	}

	long id;
	const char *sub;
	if (!api_path_id_sub(tail, &id, &sub))
		return send_err(conn, 404, "not_found", "unknown episode route");

	if (strcmp(sub, "audio") == 0) {
		if (!auth_feed(conn, db, id, episodes_feed_token))
			return send_err(conn, 401, "unauthorized", "feed token required");
		return serve_audio(conn, db, id);
	}

	if (!auth_admin(conn)) return send_err(conn, 401, "unauthorized", "admin token required");

	if (*sub == '\0') return serve_detail(conn, db, id);

	if (strcmp(sub, "recut") == 0) {
		if (strcmp(method, "POST") != 0)
			return send_err(conn, 405, "method_not_allowed", "use POST to re-cut");
		return do_recut(conn, db, id);
	}
	if (strcmp(sub, "segments") == 0) return send_rows(conn, segments_list(db, id));
	if (strncmp(sub, "segments/", 9) == 0) {
		if (strcmp(method, "PATCH") != 0 && strcmp(method, "POST") != 0)
			return send_err(conn, 405, "method_not_allowed", "use PATCH to edit a segment");
		long seg_id;
		if (!maat_parse_long(sub + 9, &seg_id))
			return send_err(conn, 404, "not_found", "unknown segment");
		return edit_segment(conn, db, id, seg_id);
	}

	return send_err(conn, 404, "not_found", "unknown episode route");
}
