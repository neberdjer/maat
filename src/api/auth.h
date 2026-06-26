// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_API_AUTH_H
#define MAAT_API_AUTH_H

#include <stdbool.h>
#include <stddef.h>

struct mg_connection;
struct db_pool;

bool auth_admin(struct mg_connection *conn);
bool auth_query_token(struct mg_connection *conn, char *out, size_t cap);
bool auth_feed(struct mg_connection *conn, struct db_pool *db, long id,
			   int (*token_ok)(struct db_pool *, long, const char *));

#endif
