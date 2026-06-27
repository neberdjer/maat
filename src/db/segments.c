// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "segments.h"

#include "core/const.h"
#include "core/util.h"
#include "db/db.h"

#include <json-c/json.h>
#include <stdio.h>

int segments_clear(struct db_pool *db, long episode_id) {
	char eid[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(eid, sizeof eid, episode_id)};
	return db_exec_ok(db, "DELETE FROM segments WHERE episode_id = $1", 1, params);
}

int segments_insert(struct db_pool *db, long episode_id, double start_s, double end_s,
					double confidence, const char *reason) {
	char eid[MAAT_INT_STR_CAP], st[MAAT_INT_STR_CAP], en[MAAT_INT_STR_CAP], cf[MAAT_INT_STR_CAP];
	snprintf(st, sizeof st, "%.3f", start_s);
	snprintf(en, sizeof en, "%.3f", end_s);
	snprintf(cf, sizeof cf, "%.4f", confidence);
	const char *params[7] = {maat_ltoa(eid, sizeof eid, episode_id), st, en, st, en, cf, reason};
	return db_exec_ok(
		db,
		"INSERT INTO segments"
		" (episode_id, original_start_s, original_end_s, start_s, end_s, confidence, reason)"
		" VALUES ($1, $2, $3, $4, $5, $6, $7)",
		7, params);
}

int segments_set_cut_path(struct db_pool *db, long segment_id, const char *cut_path) {
	char sid[MAAT_INT_STR_CAP];
	const char *params[2] = {maat_ltoa(sid, sizeof sid, segment_id), cut_path};
	return db_exec_ok(db, "UPDATE segments SET cut_path = $2 WHERE id = $1", 2, params);
}

struct json_object *segments_list(struct db_pool *db, long episode_id) {
	char eid[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(eid, sizeof eid, episode_id)};
	return db_query_rows_params(
		db,
		"SELECT id, original_start_s, original_end_s, start_s, end_s, confidence, reason,"
		" transcript_excerpt, action, false_positive, user_edited, cut_path"
		" FROM segments WHERE episode_id = $1 ORDER BY start_s",
		1, params);
}

int segments_update(struct db_pool *db, long segment_id, long episode_id, const char *false_positive,
					const char *start_s, const char *end_s, const char *action) {
	char sid[MAAT_INT_STR_CAP], eid[MAAT_INT_STR_CAP];
	const char *params[6] = {maat_ltoa(sid, sizeof sid, segment_id),
							 maat_ltoa(eid, sizeof eid, episode_id), false_positive, start_s, end_s,
							 action};
	return db_exec_params(
		db,
		"UPDATE segments SET"
		"   false_positive = COALESCE($3::boolean, false_positive),"
		"   start_s = COALESCE($4::double precision, start_s),"
		"   end_s = COALESCE($5::double precision, end_s),"
		"   action = COALESCE($6, action),"
		"   user_edited = true"
		" WHERE id = $1 AND episode_id = $2",
		6, params);
}

struct json_object *segments_removed(struct db_pool *db, long episode_id) {
	char eid[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(eid, sizeof eid, episode_id)};

	PGconn *c = db_acquire(db);
	PGresult *r = PQexecParams(
		c,
		"SELECT id, start_s, end_s FROM segments"
		" WHERE episode_id = $1 AND NOT false_positive AND action = 'removed'"
		" ORDER BY start_s",
		1, NULL, params, NULL, NULL, 0);

	struct json_object *out =
		PQresultStatus(r) == PGRES_TUPLES_OK ? db_rows_to_json(r) : json_object_new_array();
	PQclear(r);
	db_release(db, c);
	return out;
}
