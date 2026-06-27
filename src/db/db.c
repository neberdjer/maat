// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "db.h"

#include "core/log.h"

#include <json-c/json.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

struct db_pool {
	pthread_mutex_t lock;
	pthread_cond_t avail;
	PGconn **conns;
	bool *busy;
	int size;
};

struct db_pool *db_pool_open(const char *conninfo, int size) {
	if (size < 1) size = 1;

	struct db_pool *p = calloc(1, sizeof *p);
	if (!p) return NULL;

	p->conns = calloc((size_t)size, sizeof *p->conns);
	p->busy = calloc((size_t)size, sizeof *p->busy);
	if (!p->conns || !p->busy) {
		free(p->conns);
		free(p->busy);
		free(p);
		return NULL;
	}

	pthread_mutex_init(&p->lock, NULL);
	pthread_cond_init(&p->avail, NULL);
	p->size = size;

	for (int i = 0; i < size; i++) {
		PGconn *c = PQconnectdb(conninfo);
		if (PQstatus(c) != CONNECTION_OK) {
			log_error("postgres connection failed: %s", PQerrorMessage(c));
			PQfinish(c);
			for (int j = 0; j < i; j++)
				PQfinish(p->conns[j]);
			free(p->conns);
			free(p->busy);
			pthread_mutex_destroy(&p->lock);
			pthread_cond_destroy(&p->avail);
			free(p);
			return NULL;
		}
		p->conns[i] = c;
	}

	return p;
}

void db_pool_close(struct db_pool *p) {
	if (!p) return;
	for (int i = 0; i < p->size; i++)
		PQfinish(p->conns[i]);
	free(p->conns);
	free(p->busy);
	pthread_mutex_destroy(&p->lock);
	pthread_cond_destroy(&p->avail);
	free(p);
}

PGconn *db_acquire(struct db_pool *p) {
	pthread_mutex_lock(&p->lock);
	for (;;) {
		for (int i = 0; i < p->size; i++) {
			if (p->busy[i]) continue;
			p->busy[i] = true;
			PGconn *c = p->conns[i];
			pthread_mutex_unlock(&p->lock);
			if (PQstatus(c) != CONNECTION_OK) PQreset(c);
			return c;
		}
		pthread_cond_wait(&p->avail, &p->lock);
	}
}

void db_release(struct db_pool *p, PGconn *c) {
	pthread_mutex_lock(&p->lock);
	for (int i = 0; i < p->size; i++) {
		if (p->conns[i] == c) {
			p->busy[i] = false;
			break;
		}
	}
	pthread_cond_signal(&p->avail);
	pthread_mutex_unlock(&p->lock);
}

int db_exec(PGconn *c, const char *sql) {
	PGresult *r = PQexec(c, sql);
	ExecStatusType st = PQresultStatus(r);
	int ok = st == PGRES_COMMAND_OK || st == PGRES_TUPLES_OK;
	if (!ok) log_error("db exec failed: %s", PQerrorMessage(c));
	PQclear(r);
	return ok ? 0 : -1;
}

enum {
	PG_OID_BOOL = 16,
	PG_OID_INT8 = 20,
	PG_OID_INT2 = 21,
	PG_OID_INT4 = 23,
	PG_OID_FLOAT4 = 700,
	PG_OID_FLOAT8 = 701,
	PG_OID_NUMERIC = 1700,
};

static struct json_object *cell_to_json(const PGresult *r, int i, int j) {
	if (PQgetisnull(r, i, j)) return NULL;
	const char *v = PQgetvalue(r, i, j);

	switch (PQftype(r, j)) {
	case PG_OID_BOOL:
		return json_object_new_boolean(v[0] == 't');
	case PG_OID_INT2:
	case PG_OID_INT4:
	case PG_OID_INT8:
		return json_object_new_int64(strtoll(v, NULL, 10));
	case PG_OID_FLOAT4:
	case PG_OID_FLOAT8:
	case PG_OID_NUMERIC:
		return json_object_new_double(strtod(v, NULL));
	default:
		return json_object_new_string(v);
	}
}

struct json_object *db_rows_to_json(const PGresult *r) {
	struct json_object *arr = json_object_new_array();
	int rows = PQntuples(r);
	int cols = PQnfields(r);

	for (int i = 0; i < rows; i++) {
		struct json_object *obj = json_object_new_object();
		for (int j = 0; j < cols; j++) {
			json_object_object_add(obj, PQfname(r, j), cell_to_json(r, i, j));
		}
		json_object_array_add(arr, obj);
	}

	return arr;
}

int db_exec_params(struct db_pool *p, const char *sql, int nparams, const char *const *params) {
	PGconn *c = db_acquire(p);
	PGresult *r = PQexecParams(c, sql, nparams, NULL, params, NULL, NULL, 0);

	ExecStatusType st = PQresultStatus(r);
	int rc = (st == PGRES_COMMAND_OK || st == PGRES_TUPLES_OK) ? atoi(PQcmdTuples(r)) : -1;
	if (rc < 0) log_error("db exec failed: %s", PQerrorMessage(c));

	PQclear(r);
	db_release(p, c);
	return rc;
}

int db_exec_ok(struct db_pool *p, const char *sql, int nparams, const char *const *params) {
	return db_exec_params(p, sql, nparams, params) >= 0 ? 0 : -1;
}

char *db_scalar(struct db_pool *p, const char *sql, int nparams, const char *const *params) {
	PGconn *c = db_acquire(p);
	PGresult *r = PQexecParams(c, sql, nparams, NULL, params, NULL, NULL, 0);

	char *out = NULL;
	if (PQresultStatus(r) == PGRES_TUPLES_OK && PQntuples(r) >= 1 && !PQgetisnull(r, 0, 0)) {
		out = strdup(PQgetvalue(r, 0, 0));
	}

	PQclear(r);
	db_release(p, c);
	return out;
}

struct json_object *db_query_rows(struct db_pool *p, const char *sql) {
	PGconn *c = db_acquire(p);
	PGresult *r = PQexec(c, sql);

	struct json_object *out = NULL;
	if (PQresultStatus(r) == PGRES_TUPLES_OK) out = db_rows_to_json(r);

	PQclear(r);
	db_release(p, c);
	return out;
}

struct json_object *db_query_rows_params(struct db_pool *p, const char *sql, int nparams,
										 const char *const *params) {
	PGconn *c = db_acquire(p);
	PGresult *r = PQexecParams(c, sql, nparams, NULL, params, NULL, NULL, 0);

	struct json_object *out = NULL;
	if (PQresultStatus(r) == PGRES_TUPLES_OK) out = db_rows_to_json(r);

	PQclear(r);
	db_release(p, c);
	return out;
}
