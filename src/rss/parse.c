// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "parse.h"

#include "core/const.h"
#include "core/util.h"
#include "vendor/yxml/yxml.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

struct items {
	struct rss_item *a;
	size_t n;
	size_t cap;
};

static bool items_push(struct items *it, char *title, char *url, char *guid) {
	if (it->n == it->cap) {
		size_t cap = it->cap ? it->cap * 2 : 8;
		struct rss_item *na = realloc(it->a, cap * sizeof *na);
		if (!na) return false;
		it->a = na;
		it->cap = cap;
	}
	it->a[it->n++] = (struct rss_item){title, url, guid};
	return true;
}

static char *take(struct maat_buf *b) {
	maat_buf_putc(b, '\0');
	return strdup(b->data ? b->data : "");
}

static void emit_item(struct items *it, struct maat_buf *title, struct maat_buf *guid,
					  struct maat_buf *url) {
	if (!url->len) return;

	char *u = take(url);
	char *t = take(title);
	char *g = guid->len ? take(guid) : (u ? strdup(u) : NULL);
	if (!u || !t || !g || !items_push(it, t, u, g)) {
		free(u);
		free(t);
		free(g);
	}
}

int rss_parse(const char *xml, size_t len, struct rss_item **out, size_t *count) {
	*out = NULL;
	*count = 0;

	char stack[MAAT_YXML_STACK];
	yxml_t x;
	yxml_init(&x, stack, sizeof stack);

	struct items items = {0};
	struct maat_buf title = {0}, guid = {0}, url = {0};
	struct maat_buf *cur = NULL;
	bool cap_url = false;
	int depth = 0, item_depth = -1;

	for (size_t i = 0; i < len; i++) {
		yxml_ret_t r = yxml_parse(&x, xml[i]);
		if (r < 0) break;

		switch (r) {
		case YXML_ELEMSTART:
			depth++;
			if (strcmp(x.elem, "item") == 0) {
				item_depth = depth;
				cur = NULL;
				maat_buf_free(&title);
				maat_buf_free(&guid);
				maat_buf_free(&url);
			} else if (item_depth > 0 && depth == item_depth + 1) {
				if (strcmp(x.elem, "title") == 0)
					cur = &title;
				else if (strcmp(x.elem, "guid") == 0)
					cur = &guid;
				else
					cur = NULL;
			}
			break;
		case YXML_CONTENT:
			if (cur) maat_buf_puts(cur, x.data);
			break;
		case YXML_ATTRSTART:
			cap_url = item_depth > 0 && strcmp(x.elem, "enclosure") == 0 &&
					  strcmp(x.attr, "url") == 0;
			break;
		case YXML_ATTRVAL:
			if (cap_url) maat_buf_puts(&url, x.data);
			break;
		case YXML_ATTREND:
			cap_url = false;
			break;
		case YXML_ELEMEND:
			if (item_depth > 0 && depth == item_depth) {
				emit_item(&items, &title, &guid, &url);
				item_depth = -1;
			}
			cur = NULL;
			depth--;
			break;
		default:
			break;
		}
	}

	maat_buf_free(&title);
	maat_buf_free(&guid);
	maat_buf_free(&url);
	*out = items.a;
	*count = items.n;
	return 0;
}

void rss_items_free(struct rss_item *items, size_t count) {
	for (size_t i = 0; i < count; i++) {
		free(items[i].title);
		free(items[i].url);
		free(items[i].guid);
	}
	free(items);
}
