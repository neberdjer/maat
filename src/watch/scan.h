// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_WATCH_SCAN_H
#define MAAT_WATCH_SCAN_H

#include <stdbool.h>
#include <stddef.h>

struct db_pool;

bool scan_path_ok(const char *path, char *resolved, size_t cap);

void scan_enqueue_all(struct db_pool *db);
void scan_submit(struct db_pool *db, long watch_dir_id, const char *path, bool recursive);
void scan_dir(struct db_pool *db, long watch_dir_id, const char *path, bool recursive);

#endif
