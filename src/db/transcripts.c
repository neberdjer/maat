// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "transcripts.h"

#include "core/const.h"
#include "core/util.h"
#include "db/db.h"

#include <json-c/json.h>
#include <stdlib.h>

void transcripts_seg_append(struct json_object *segs, struct maat_buf *buf, double start,
							double end, const char *text) {
	struct json_object *o = json_object_new_object();
	json_object_object_add(o, "start_s", json_object_new_double(start));
	json_object_object_add(o, "end_s", json_object_new_double(end));
	json_object_object_add(o, "text", json_object_new_string(text));
	json_object_array_add(segs, o);

	if (buf->len) maat_buf_putc(buf, ' ');
	maat_buf_puts(buf, text);
}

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
