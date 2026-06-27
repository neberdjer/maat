// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "transcripts.h"

#include "core/const.h"
#include "core/util.h"
#include "db/db.h"

#include <json-c/json.h>
#include <stdlib.h>

int transcripts_save(struct db_pool *db, long episode_id, const char *kind,
					 const char *text, const char *segments_json) {
	char eid[MAAT_INT_STR_CAP];
	const char *params[4] = {maat_ltoa(eid, sizeof eid, episode_id), kind, text, segments_json};
	return db_exec_ok(
		db,
		"INSERT INTO transcripts (episode_id, kind, text, segments)"
		" VALUES ($1, $2, $3, $4::jsonb)"
		" ON CONFLICT (episode_id, kind) DO UPDATE SET text = EXCLUDED.text,"
		" segments = EXCLUDED.segments",
		4, params);
}

char *transcripts_text(struct db_pool *db, long episode_id, const char *kind) {
	char eid[MAAT_INT_STR_CAP];
	const char *params[2] = {maat_ltoa(eid, sizeof eid, episode_id), kind};
	return db_scalar(db, "SELECT text FROM transcripts WHERE episode_id = $1 AND kind = $2", 2,
					 params);
}

struct json_object *transcripts_segments(struct db_pool *db, long episode_id, const char *kind) {
	char eid[MAAT_INT_STR_CAP];
	const char *params[2] = {maat_ltoa(eid, sizeof eid, episode_id), kind};
	char *v = db_scalar(
		db, "SELECT segments::text FROM transcripts WHERE episode_id = $1 AND kind = $2", 2, params);
	if (!v) return NULL;
	struct json_object *o = json_tokener_parse(v);
	free(v);
	return o;
}
