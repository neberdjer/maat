// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_RSS_GENERATE_H
#define MAAT_RSS_GENERATE_H

struct db_pool;

char *rss_generate(struct db_pool *db, long feed_id, const char *base_url);

#endif
