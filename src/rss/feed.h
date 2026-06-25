// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_RSS_FEED_H
#define MAAT_RSS_FEED_H

struct db_pool;

void feed_submit(struct db_pool *db, long feed_id, const char *url);
void feed_enqueue_all(struct db_pool *db);

#endif
