// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_DB_H
#define MAAT_DB_H

#include <libpq-fe.h>

struct db_pool;
struct json_object;

struct db_pool *db_pool_open(const char *conninfo, int size);
void db_pool_close(struct db_pool *p);

PGconn *db_acquire(struct db_pool *p);
void db_release(struct db_pool *p, PGconn *c);

int db_exec(PGconn *c, const char *sql);

int db_exec_params(struct db_pool *p, const char *sql, int nparams, const char *const *params);
int db_exec_ok(struct db_pool *p, const char *sql, int nparams, const char *const *params);
char *db_scalar(struct db_pool *p, const char *sql, int nparams, const char *const *params);

struct json_object *db_rows_to_json(const PGresult *r);

struct json_object *db_query_rows(struct db_pool *p, const char *sql);
struct json_object *db_query_rows_params(struct db_pool *p, const char *sql, int nparams,
										 const char *const *params);

int db_migrate(struct db_pool *p);

#endif
