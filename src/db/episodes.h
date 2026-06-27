// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_DB_EPISODES_H
#define MAAT_DB_EPISODES_H

struct db_pool;
struct json_object;

typedef void (*episode_id_fn)(long id, void *ud);

long episodes_upsert(struct db_pool *db, long watch_dir_id, const char *source,
					 const char *sha256, const char *title, long size_bytes, long mtime,
					 double duration_s);

struct json_object *episodes_known_guids(struct db_pool *db, long feed_id);
char *episodes_feed_token(struct db_pool *db, long episode_id);
long episodes_feed_insert(struct db_pool *db, long feed_id, const char *guid, const char *source,
						  const char *sha256, const char *title, long size_bytes, long mtime,
						  double duration_s);

struct json_object *episodes_known(struct db_pool *db, long watch_dir_id);
struct json_object *episodes_get(struct db_pool *db, long id);
int episodes_request_recut(struct db_pool *db, long id);

int episodes_claim(struct db_pool *db, long id);
int episodes_claim_detect(struct db_pool *db, long id);
int episodes_claim_cut(struct db_pool *db, long id);
char *episodes_source(struct db_pool *db, long id);
char *episodes_audio_path(struct db_pool *db, long id);
double episodes_duration(struct db_pool *db, long id);
char *episodes_ad_mode(struct db_pool *db, long id);
int episodes_finish_transcribe(struct db_pool *db, long id, double duration_s);
int episodes_finish_cut(struct db_pool *db, long id, const char *output_path, double out_duration_s);
int episodes_set_done(struct db_pool *db, long id);
int episodes_set_error(struct db_pool *db, long id, const char *msg);
int episodes_reset_stuck(struct db_pool *db);
int episodes_reset_stuck_detect(struct db_pool *db);
int episodes_reset_stuck_cut(struct db_pool *db);
int episodes_each_status(struct db_pool *db, const char *status, episode_id_fn fn, void *ud);

struct json_object *episodes_list(struct db_pool *db);

#endif
