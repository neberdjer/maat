// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "db.h"

#include "core/log.h"

#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>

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
