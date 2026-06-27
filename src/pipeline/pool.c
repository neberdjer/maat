// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "pool.h"

#include "core/const.h"
#include "core/log.h"
#include "pipeline/job.h"

#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>

struct worker_pool {
	pthread_mutex_t lock;
	pthread_cond_t cond;
	struct job *head;
	struct job *tail;
	pthread_t *threads;
	int nthreads;
	bool stopping;
	bool started;
};

static struct worker_pool g_pools[POOL_LANE_COUNT];

static void job_free(struct job *j) {
	if (j->free_arg) j->free_arg(j->arg);
	free(j);
}

static struct job *dequeue(struct worker_pool *p) {
	struct job *j = p->head;
	if (j) {
		p->head = j->next;
		if (!p->head) p->tail = NULL;
	}
	return j;
}

static void *worker(void *arg) {
	struct worker_pool *p = arg;
	pthread_mutex_lock(&p->lock);
	while (!p->stopping) {
		struct job *j = dequeue(p);
		if (!j) {
			pthread_cond_wait(&p->cond, &p->lock);
			continue;
		}
		pthread_mutex_unlock(&p->lock);
		j->run(j->arg);
		job_free(j);
		pthread_mutex_lock(&p->lock);
	}
	pthread_mutex_unlock(&p->lock);
	return NULL;
}

static int one_start(struct worker_pool *p, int workers) {
	if (workers < 1) workers = 1;

	p->stopping = false;
	p->head = NULL;
	p->tail = NULL;
	pthread_mutex_init(&p->lock, NULL);
	pthread_cond_init(&p->cond, NULL);

	p->threads = calloc((size_t)workers, sizeof *p->threads);
	if (!p->threads) return -1;

	p->nthreads = 0;
	for (int i = 0; i < workers; i++) {
		if (pthread_create(&p->threads[i], NULL, worker, p) != 0) break;
		p->nthreads++;
	}
	if (p->nthreads == 0) {
		free(p->threads);
		p->threads = NULL;
		return -1;
	}

	p->started = true;
	return 0;
}

static void one_stop(struct worker_pool *p) {
	if (!p->started) return;
	p->started = false;

	pthread_mutex_lock(&p->lock);
	p->stopping = true;
	pthread_cond_broadcast(&p->cond);
	pthread_mutex_unlock(&p->lock);

	for (int i = 0; i < p->nthreads; i++)
		pthread_join(p->threads[i], NULL);

	for (struct job *j = p->head; j;) {
		struct job *next = j->next;
		job_free(j);
		j = next;
	}
	p->head = NULL;
	p->tail = NULL;

	free(p->threads);
	p->threads = NULL;
	pthread_mutex_destroy(&p->lock);
	pthread_cond_destroy(&p->cond);
}

int pool_start(int workers) {
	if (one_start(&g_pools[POOL_GENERAL], workers) != 0) return -1;
	if (one_start(&g_pools[POOL_GPU], MAAT_TRANSCRIBE_WORKERS) != 0) {
		one_stop(&g_pools[POOL_GENERAL]);
		return -1;
	}
	if (one_start(&g_pools[POOL_CUT], MAAT_CUT_WORKERS) != 0) {
		one_stop(&g_pools[POOL_GPU]);
		one_stop(&g_pools[POOL_GENERAL]);
		return -1;
	}
	if (one_start(&g_pools[POOL_NET], MAAT_NET_WORKERS) != 0) {
		one_stop(&g_pools[POOL_CUT]);
		one_stop(&g_pools[POOL_GPU]);
		one_stop(&g_pools[POOL_GENERAL]);
		return -1;
	}

	log_info("worker pool: %d general + %d transcribe + %d cut + %d net",
			 g_pools[POOL_GENERAL].nthreads, g_pools[POOL_GPU].nthreads, g_pools[POOL_CUT].nthreads,
			 g_pools[POOL_NET].nthreads);
	return 0;
}

void pool_stop(void) {
	one_stop(&g_pools[POOL_NET]);
	one_stop(&g_pools[POOL_CUT]);
	one_stop(&g_pools[POOL_GPU]);
	one_stop(&g_pools[POOL_GENERAL]);
}

void pool_submit(enum pool_lane lane, void (*run)(void *arg), void *arg,
				 void (*free_arg)(void *arg)) {
	struct job *j = calloc(1, sizeof *j);
	if (!j) {
		if (free_arg) free_arg(arg);
		return;
	}
	j->run = run;
	j->arg = arg;
	j->free_arg = free_arg;

	struct worker_pool *p = &g_pools[lane];
	pthread_mutex_lock(&p->lock);
	if (p->tail) {
		p->tail->next = j;
	} else {
		p->head = j;
	}
	p->tail = j;
	pthread_cond_signal(&p->cond);
	pthread_mutex_unlock(&p->lock);
}
