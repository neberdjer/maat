// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_DB_SEGMENTS_H
#define MAAT_DB_SEGMENTS_H

struct db_pool;
struct json_object;

int segments_clear(struct db_pool *db, long episode_id);
int segments_insert(struct db_pool *db, long episode_id, double start_s, double end_s,
					double confidence, const char *reason);
int segments_set_cut_path(struct db_pool *db, long segment_id, const char *cut_path);

struct json_object *segments_removed(struct db_pool *db, long episode_id);

#endif
