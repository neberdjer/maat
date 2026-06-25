// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_PIPELINE_POOL_H
#define MAAT_PIPELINE_POOL_H

#include <stdbool.h>

struct db_pool;

int pool_start(struct db_pool *db, int workers);
void pool_stop(void);

void pool_submit_scan(long watch_dir_id, const char *path, bool recursive);

#endif
