// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_DB_EPISODES_H
#define MAAT_DB_EPISODES_H

struct db_pool;
struct json_object;

int episodes_insert_pending(struct db_pool *db, long watch_dir_id, const char *source,
							const char *sha256, const char *title, long size_bytes, long mtime);

struct json_object *episodes_known(struct db_pool *db, long watch_dir_id);

struct json_object *episodes_list(struct db_pool *db);

#endif
