// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_DB_FEEDS_H
#define MAAT_DB_FEEDS_H

struct db_pool;
struct json_object;

typedef void (*feed_fn)(long id, const char *source_url, void *ud);

long feeds_insert(struct db_pool *db, const char *source_url);
int feeds_each(struct db_pool *db, feed_fn fn, void *ud);
char *feeds_token(struct db_pool *db, long feed_id);
struct json_object *feeds_list(struct db_pool *db);

#endif
