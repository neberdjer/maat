// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_RSS_PARSE_H
#define MAAT_RSS_PARSE_H

#include <stddef.h>

struct rss_item {
	char *title;
	char *url;
	char *guid;
};

int rss_parse(const char *xml, size_t len, struct rss_item **out, size_t *count);
void rss_items_free(struct rss_item *items, size_t count);

#endif
