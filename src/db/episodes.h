// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_DB_EPISODES_H
#define MAAT_DB_EPISODES_H

struct db_pool;
struct json_object;

typedef void (*episode_id_fn)(long id, void *ud);

long episodes_upsert(struct db_pool *db, long watch_dir_id, const char *source,
					 const char *sha256, const char *title, long size_bytes, long mtime);

struct json_object *episodes_known(struct db_pool *db, long watch_dir_id);

int episodes_claim(struct db_pool *db, long id);
char *episodes_source(struct db_pool *db, long id);
int episodes_finish_transcribe(struct db_pool *db, long id, double duration_s);
int episodes_set_error(struct db_pool *db, long id, const char *msg);
int episodes_reset_stuck(struct db_pool *db);
int episodes_each_pending(struct db_pool *db, episode_id_fn fn, void *ud);

struct json_object *episodes_list(struct db_pool *db);

#endif
