// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "generate.h"

#include "core/const.h"
#include "core/util.h"
#include "db/db.h"

#include <stdlib.h>

static void xml_escape(struct maat_buf *b, const char *s) {
	for (; *s; s++) {
		switch (*s) {
		case '&':
			maat_buf_puts(b, "&amp;");
			break;
		case '<':
			maat_buf_puts(b, "&lt;");
			break;
		case '>':
			maat_buf_puts(b, "&gt;");
			break;
		case '"':
			maat_buf_puts(b, "&quot;");
			break;
		default:
			maat_buf_putc(b, *s);
		}
	}
}

char *rss_generate(struct db_pool *db, long feed_id, const char *base_url) {
	char fid[MAAT_INT_STR_CAP];
	const char *params[1] = {maat_ltoa(fid, sizeof fid, feed_id)};

	PGconn *c = db_acquire(db);
	PGresult *fr = PQexecParams(
		c, "SELECT COALESCE(title, source_url), token FROM feeds WHERE id = $1", 1, NULL, params,
		NULL, NULL, 0);
	if (PQresultStatus(fr) != PGRES_TUPLES_OK || PQntuples(fr) == 0) {
		PQclear(fr);
		db_release(db, c);
		return NULL;
	}
	const char *title = PQgetvalue(fr, 0, 0);
	const char *token = PQgetvalue(fr, 0, 1);

	PGresult *r = PQexecParams(
		c,
		"SELECT id, COALESCE(title, ''), COALESCE(guid, '') FROM episodes"
		" WHERE feed_id = $1 AND status = 'done' ORDER BY created_at DESC, id DESC",
		1, NULL, params, NULL, NULL, 0);

	struct maat_buf b = {0};
	maat_buf_puts(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
					  "<rss version=\"2.0\"><channel>\n<title>");
	xml_escape(&b, title);
	maat_buf_puts(&b, "</title>\n");

	if (PQresultStatus(r) == PGRES_TUPLES_OK) {
		int n = PQntuples(r);
		for (int i = 0; i < n; i++) {
			const char *eid = PQgetvalue(r, i, 0);
			const char *etitle = PQgetvalue(r, i, 1);
			const char *eguid = PQgetvalue(r, i, 2);

			maat_buf_puts(&b, "<item><title>");
			xml_escape(&b, etitle);
			maat_buf_puts(&b, "</title><guid>");
			xml_escape(&b, eguid[0] ? eguid : eid);
			maat_buf_puts(&b, "</guid><enclosure url=\"");
			xml_escape(&b, base_url);
			maat_buf_printf(&b, "/api/v1/episodes/%s/audio?token=", eid);
			xml_escape(&b, token);
			maat_buf_puts(&b, "\" type=\"audio/mpeg\"/></item>\n");
		}
	}

	maat_buf_puts(&b, "</channel></rss>\n");
	maat_buf_putc(&b, '\0');

	PQclear(r);
	PQclear(fr);
	db_release(db, c);
	return b.data;
}
