// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_API_RESPOND_H
#define MAAT_API_RESPOND_H

#include <stdbool.h>
#include <stddef.h>

struct mg_connection;
struct json_object;

bool api_path_id_sub(const char *tail, long *id, const char **sub);

int send_body(struct mg_connection *conn, int status, const char *ctype, const char *body,
			  size_t len);
int send_ok(struct mg_connection *conn, struct json_object *data);
int send_err(struct mg_connection *conn, int status, const char *code, const char *message);
int send_rows(struct mg_connection *conn, struct json_object *rows);

#endif
