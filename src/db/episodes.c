// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "episodes.h"

#include "core/const.h"
#include "core/util.h"
#include "db/db.h"

#include <json-c/json.h>
#include <stdio.h>
#include <stdlib.h>

long episodes_upsert(struct db_pool *db, long watch_dir_id, const char *source,
					 const char *sha256, const char *title, long size_bytes, long mtime,
					 double duration_s) {
	char wid[MAAT_INT_STR_CAP], sz[MAAT_INT_STR_CAP], mt[MAAT_INT_STR_CAP], dur[MAAT_INT_STR_CAP];
	const char *durp = NULL;
	if (duration_s > 0) {
		snprintf(dur, sizeof dur, "%.3f", duration_s);
		durp = dur;
	}
	const char *params[7] = {maat_ltoa(wid, sizeof wid, watch_dir_id),
							 source,
							 sha256,
							 title,
							 maat_ltoa(sz, sizeof sz, size_bytes),
							 maat_ltoa(mt, sizeof mt, mtime),
							 durp};

	char *id = db_scalar(
		db,
		"INSERT INTO episodes (watch_dir_id, source, sha256, title, size_bytes, mtime, duration_s)"
		" VALUES ($1, $2, $3, $4, $5, $6, $7)"
		" ON CONFLICT (source) DO UPDATE SET"
		"   sha256 = EXCLUDED.sha256,"
		"   size_bytes = EXCLUDED.size_bytes,"
		"   mtime = EXCLUDED.mtime,"
		"   status = CASE WHEN episodes.sha256 IS DISTINCT FROM EXCLUDED.sha256"
		"                 THEN 'pending' ELSE episodes.status END,"
		"   error = CASE WHEN episodes.sha256 IS DISTINCT FROM EXCLUDED.sha256"
		"                THEN NULL ELSE episodes.error END,"
		"   duration_s = CASE WHEN episodes.sha256 IS DISTINCT FROM EXCLUDED.sha256"
		"                     THEN EXCLUDED.duration_s ELSE episodes.duration_s END,"
		"   updated_at = now()"
		" RETURNING CASE WHEN status = 'pending' THEN id ELSE 0 END",
		7, params);

	long out = id ? atol(id) : -1;
	free(id);
	return out;
}

struct json_object *episodes_known_guids(struct db_pool *db, long feed_id) {
	char fid[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(fid, sizeof fid, feed_id)};

	PGconn *c = db_acquire(db);
	PGresult *r = PQexecParams(c, "SELECT guid FROM episodes WHERE feed_id = $1", 1, NULL, params,
							   NULL, NULL, 0);

	struct json_object *set = json_object_new_object();
	if (PQresultStatus(r) == PGRES_TUPLES_OK) {
		int n = PQntuples(r);
		for (int i = 0; i < n; i++)
			json_object_object_add(set, PQgetvalue(r, i, 0), NULL);
	}

	PQclear(r);
	db_release(db, c);
	return set;
}

char *episodes_feed_token(struct db_pool *db, long episode_id) {
	char eid[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(eid, sizeof eid, episode_id)};
	return db_scalar(db,
					 "SELECT f.token FROM episodes e JOIN feeds f ON f.id = e.feed_id"
					 " WHERE e.id = $1",
					 1, params);
}

long episodes_feed_insert(struct db_pool *db, long feed_id, const char *guid, const char *source,
						  const char *sha256, const char *title, long size_bytes, long mtime,
						  double duration_s) {
	char fid[MAAT_INT_STR_CAP], sz[MAAT_INT_STR_CAP], mt[MAAT_INT_STR_CAP], dur[MAAT_INT_STR_CAP];
	const char *durp = NULL;
	if (duration_s > 0) {
		snprintf(dur, sizeof dur, "%.3f", duration_s);
		durp = dur;
	}
	const char *params[8] = {maat_ltoa(fid, sizeof fid, feed_id),
							 guid,
							 source,
							 sha256,
							 title,
							 maat_ltoa(sz, sizeof sz, size_bytes),
							 maat_ltoa(mt, sizeof mt, mtime),
							 durp};

	char *id = db_scalar(
		db,
		"INSERT INTO episodes (feed_id, guid, source, sha256, title, size_bytes, mtime, duration_s)"
		" VALUES ($1, $2, $3, $4, $5, $6, $7, $8) ON CONFLICT (source) DO NOTHING RETURNING id",
		8, params);

	long out = id ? atol(id) : -1;
	free(id);
	return out;
}

int episodes_claim(struct db_pool *db, long id) {
	char idb[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(idb, sizeof idb, id)};
	return db_exec_params(
		db,
		"UPDATE episodes SET status = 'transcribing', updated_at = now()"
		" WHERE id = $1 AND status = 'pending'",
		1, params);
}

int episodes_claim_detect(struct db_pool *db, long id) {
	char idb[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(idb, sizeof idb, id)};
	return db_exec_params(
		db,
		"UPDATE episodes SET status = 'processing', updated_at = now()"
		" WHERE id = $1 AND status = 'detecting'",
		1, params);
}

int episodes_claim_cut(struct db_pool *db, long id) {
	char idb[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(idb, sizeof idb, id)};
	return db_exec_params(
		db,
		"UPDATE episodes SET status = 'cutting', updated_at = now()"
		" WHERE id = $1 AND status = 'processing'"
		" AND EXISTS (SELECT 1 FROM segments s WHERE s.episode_id = $1)",
		1, params);
}

char *episodes_source(struct db_pool *db, long id) {
	char idb[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(idb, sizeof idb, id)};
	return db_scalar(db, "SELECT source FROM episodes WHERE id = $1", 1, params);
}

char *episodes_audio_path(struct db_pool *db, long id) {
	char idb[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(idb, sizeof idb, id)};
	return db_scalar(db, "SELECT COALESCE(output_path, source) FROM episodes WHERE id = $1", 1,
					 params);
}

double episodes_duration(struct db_pool *db, long id) {
	char idb[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(idb, sizeof idb, id)};
	char *v = db_scalar(db, "SELECT duration_s FROM episodes WHERE id = $1", 1, params);
	double d = v ? atof(v) : 0;
	free(v);
	return d;
}

char *episodes_ad_mode(struct db_pool *db, long id) {
	char idb[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(idb, sizeof idb, id)};
	return db_scalar(
		db,
		"SELECT COALESCE(w.ad_mode, f.ad_mode,"
		"   (SELECT value FROM settings WHERE key = 'ad_mode'), 'cut')"
		" FROM episodes e"
		" LEFT JOIN watch_dirs w ON w.id = e.watch_dir_id"
		" LEFT JOIN feeds f ON f.id = e.feed_id"
		" WHERE e.id = $1",
		1, params);
}

int episodes_finish_transcribe(struct db_pool *db, long id, double duration_s) {
	char idb[MAAT_INT_STR_CAP], dur[MAAT_INT_STR_CAP];
	snprintf(dur, sizeof dur, "%.3f", duration_s);
	const char *params[2] = {maat_ltoa(idb, sizeof idb, id), dur};
	// duration is set at ingest (ffprobe); only backfill from the transcript tail
	// if the ingest probe was unavailable.
	return db_exec_ok(
		db,
		"UPDATE episodes SET status = 'detecting', duration_s = COALESCE(duration_s, $2),"
		" updated_at = now() WHERE id = $1",
		2, params);
}

int episodes_finish_cut(struct db_pool *db, long id, const char *output_path,
						double out_duration_s) {
	char idb[MAAT_INT_STR_CAP], dur[MAAT_INT_STR_CAP];
	snprintf(dur, sizeof dur, "%.3f", out_duration_s);
	const char *params[3] = {maat_ltoa(idb, sizeof idb, id), output_path, dur};
	return db_exec_ok(
		db,
		"UPDATE episodes SET status = 'done', output_path = $2, out_duration_s = $3,"
		" updated_at = now() WHERE id = $1",
		3, params);
}

int episodes_set_done(struct db_pool *db, long id) {
	char idb[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(idb, sizeof idb, id)};
	return db_exec_ok(db, "UPDATE episodes SET status = 'done', updated_at = now() WHERE id = $1", 1,
					  params);
}

int episodes_set_error(struct db_pool *db, long id, const char *msg) {
	char idb[MAAT_INT_STR_CAP];
	const char *params[2] = {maat_ltoa(idb, sizeof idb, id), msg};
	return db_exec_ok(
		db, "UPDATE episodes SET status = 'error', error = $2, updated_at = now() WHERE id = $1", 2,
		params);
}

int episodes_reset_stuck(struct db_pool *db) {
	return db_exec_params(
		db, "UPDATE episodes SET status = 'pending', updated_at = now() WHERE status = 'transcribing'",
		0, NULL);
}

int episodes_reset_stuck_detect(struct db_pool *db) {
	return db_exec_params(
		db,
		"UPDATE episodes SET status = 'detecting', updated_at = now()"
		" WHERE status = 'processing'"
		" AND NOT EXISTS (SELECT 1 FROM segments s WHERE s.episode_id = episodes.id)",
		0, NULL);
}

int episodes_reset_stuck_cut(struct db_pool *db) {
	return db_exec_params(
		db, "UPDATE episodes SET status = 'processing', updated_at = now() WHERE status = 'cutting'",
		0, NULL);
}

int episodes_each_status(struct db_pool *db, const char *status, episode_id_fn fn, void *ud) {
	const char *params[1] = {status};
	PGconn *c = db_acquire(db);
	PGresult *r = PQexecParams(c, "SELECT id FROM episodes WHERE status = $1 ORDER BY id", 1, NULL,
							   params, NULL, NULL, 0);

	int rc = -1;
	if (PQresultStatus(r) == PGRES_TUPLES_OK) {
		int n = PQntuples(r);
		for (int i = 0; i < n; i++)
			fn(atol(PQgetvalue(r, i, 0)), ud);
		rc = n;
	}

	PQclear(r);
	db_release(db, c);
	return rc;
}

struct json_object *episodes_known(struct db_pool *db, long watch_dir_id) {
	char wid[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(wid, sizeof wid, watch_dir_id)};

	PGconn *c = db_acquire(db);
	PGresult *r = PQexecParams(
		c, "SELECT source, size_bytes, mtime FROM episodes WHERE watch_dir_id = $1",
		1, NULL, params, NULL, NULL, 0);

	struct json_object *map = json_object_new_object();
	if (PQresultStatus(r) == PGRES_TUPLES_OK) {
		int n = PQntuples(r);
		for (int i = 0; i < n; i++) {
			char val[MAAT_INT_STR_CAP * 2];
			snprintf(val, sizeof val, "%s:%s", PQgetvalue(r, i, 1), PQgetvalue(r, i, 2));
			json_object_object_add(map, PQgetvalue(r, i, 0), json_object_new_string(val));
		}
	}

	PQclear(r);
	db_release(db, c);
	return map;
}

struct json_object *episodes_list(struct db_pool *db) {
	return db_query_rows(
		db,
		"SELECT id, title, source, sha256, status, duration_s, created_at"
		" FROM episodes ORDER BY created_at DESC, id DESC");
}

struct json_object *episodes_get(struct db_pool *db, long id) {
	char idb[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(idb, sizeof idb, id)};
	struct json_object *rows = db_query_rows_params(
		db,
		"SELECT id, feed_id, watch_dir_id, guid, title, source, output_path, sha256, status,"
		" duration_s, out_duration_s, error, created_at, updated_at FROM episodes WHERE id = $1",
		1, params);
	if (!rows) return NULL;

	struct json_object *obj = NULL;
	if (json_object_array_length(rows) > 0)
		obj = json_object_get(json_object_array_get_idx(rows, 0));
	json_object_put(rows);
	return obj;
}

int episodes_request_recut(struct db_pool *db, long id) {
	char idb[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(idb, sizeof idb, id)};
	char *v = db_scalar(db,
						"UPDATE episodes SET status = 'processing', updated_at = now()"
						" WHERE id = $1 AND status IN ('done', 'error') RETURNING id",
						1, params);
	int ok = v != NULL;
	free(v);
	return ok;
}
