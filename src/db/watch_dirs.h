// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_DB_WATCH_DIRS_H
#define MAAT_DB_WATCH_DIRS_H

#include <stdbool.h>

struct db_pool;
struct json_object;

typedef void (*watch_dir_fn)(long id, const char *path, bool recursive, void *ud);

long watch_dirs_insert(struct db_pool *db, const char *path);
int watch_dirs_each(struct db_pool *db, watch_dir_fn fn, void *ud);
struct json_object *watch_dirs_list(struct db_pool *db);

#endif
