// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "auth.h"

#include "config/config.h"
#include "core/const.h"
#include "vendor/civetweb/civetweb.h"

#include <string.h>

static bool ct_eq(const char *a, const char *b) {
	size_t n = strlen(a);
	if (n != strlen(b)) return false;
	volatile unsigned char d = 0;
	for (size_t i = 0; i < n; i++)
		d |= (unsigned char)(a[i] ^ b[i]);
	return d == 0;
}

bool auth_admin(struct mg_connection *conn) {
	const char *token = config()->api_token;
	// open only when no token is set; config_load refuses to start in this state
	// unless bound to loopback, so this is reachable for localhost dev only.
	if (!token || !token[0]) return true;

	const char *h = mg_get_header(conn, "Authorization");
	if (!h || strncmp(h, "Bearer ", 7) != 0) return false;
	return ct_eq(h + 7, token);
}

bool auth_query_token(struct mg_connection *conn, char *out, size_t cap) {
	const char *qs = mg_get_request_info(conn)->query_string;
	if (!qs) return false;
	return mg_get_var(qs, strlen(qs), "token", out, cap) > 0;
}

bool auth_feed(struct mg_connection *conn, struct db_pool *db, long id,
			   int (*token_ok)(struct db_pool *, long, const char *)) {
	if (auth_admin(conn)) return true;
	char tok[MAAT_TOKEN_CAP];
	return auth_query_token(conn, tok, sizeof tok) && token_ok(db, id, tok);
}
