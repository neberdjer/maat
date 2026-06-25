// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#define _XOPEN_SOURCE 700

#include "pool.h"

#include "core/log.h"
#include "pipeline/job.h"
#include "watch/scan.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

static struct {
	pthread_mutex_t lock;
	pthread_cond_t cond;
	struct job *head;
	struct job *tail;
	pthread_t *threads;
	int nthreads;
	bool stopping;
	bool started;
	struct db_pool *db;
} g_pool;

static void job_free(struct job *j) {
	free(j->path);
	free(j);
}

static struct job *dequeue(void) {
	struct job *j = g_pool.head;
	if (j) {
		g_pool.head = j->next;
		if (!g_pool.head) g_pool.tail = NULL;
	}
	return j;
}

static void dispatch(struct job *j) {
	switch (j->type) {
	case JOB_SCAN_DIR:
		scan_dir(g_pool.db, j->watch_dir_id, j->path, j->recursive);
		break;
	}
}

static void *worker(void *arg) {
	(void)arg;
	pthread_mutex_lock(&g_pool.lock);
	while (!g_pool.stopping) {
		struct job *j = dequeue();
		if (!j) {
			pthread_cond_wait(&g_pool.cond, &g_pool.lock);
			continue;
		}
		pthread_mutex_unlock(&g_pool.lock);
		dispatch(j);
		job_free(j);
		pthread_mutex_lock(&g_pool.lock);
	}
	pthread_mutex_unlock(&g_pool.lock);
	return NULL;
}

int pool_start(struct db_pool *db, int workers) {
	if (workers < 1) workers = 1;

	g_pool.db = db;
	g_pool.stopping = false;
	g_pool.head = NULL;
	g_pool.tail = NULL;
	pthread_mutex_init(&g_pool.lock, NULL);
	pthread_cond_init(&g_pool.cond, NULL);

	g_pool.threads = calloc((size_t)workers, sizeof *g_pool.threads);
	if (!g_pool.threads) return -1;

	g_pool.nthreads = 0;
	for (int i = 0; i < workers; i++) {
		if (pthread_create(&g_pool.threads[i], NULL, worker, NULL) != 0) break;
		g_pool.nthreads++;
	}
	if (g_pool.nthreads == 0) {
		free(g_pool.threads);
		g_pool.threads = NULL;
		return -1;
	}

	g_pool.started = true;
	log_info("worker pool: %d threads", g_pool.nthreads);
	return 0;
}

void pool_stop(void) {
	if (!g_pool.started) return;
	g_pool.started = false;

	pthread_mutex_lock(&g_pool.lock);
	g_pool.stopping = true;
	pthread_cond_broadcast(&g_pool.cond);
	pthread_mutex_unlock(&g_pool.lock);

	for (int i = 0; i < g_pool.nthreads; i++)
		pthread_join(g_pool.threads[i], NULL);

	for (struct job *j = g_pool.head; j;) {
		struct job *next = j->next;
		job_free(j);
		j = next;
	}
	g_pool.head = NULL;
	g_pool.tail = NULL;

	free(g_pool.threads);
	g_pool.threads = NULL;
	pthread_mutex_destroy(&g_pool.lock);
	pthread_cond_destroy(&g_pool.cond);
}

void pool_submit_scan(long watch_dir_id, const char *path, bool recursive) {
	struct job *j = calloc(1, sizeof *j);
	if (!j) return;
	j->type = JOB_SCAN_DIR;
	j->watch_dir_id = watch_dir_id;
	j->path = strdup(path);
	j->recursive = recursive;
	if (!j->path) {
		free(j);
		return;
	}

	pthread_mutex_lock(&g_pool.lock);
	if (g_pool.tail) {
		g_pool.tail->next = j;
	} else {
		g_pool.head = j;
	}
	g_pool.tail = j;
	pthread_cond_signal(&g_pool.cond);
	pthread_mutex_unlock(&g_pool.lock);
}
