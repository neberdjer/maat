// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "scheduler.h"

#include "config/settings.h"
#include "core/const.h"
#include "core/log.h"
#include "rss/feed.h"
#include "watch/scan.h"

#include <pthread.h>
#include <time.h>

static struct {
	pthread_t thread;
	pthread_mutex_t lock;
	pthread_cond_t cond;
	bool stopping;
	bool started;
	struct db_pool *db;
	long interval;
} g_sched;

static void *run(void *arg) {
	(void)arg;
	pthread_mutex_lock(&g_sched.lock);
	while (!g_sched.stopping) {
		pthread_mutex_unlock(&g_sched.lock);
		scan_enqueue_all(g_sched.db);
		feed_enqueue_all(g_sched.db);
		pthread_mutex_lock(&g_sched.lock);
		if (g_sched.stopping) break;

		struct timespec ts;
		clock_gettime(CLOCK_REALTIME, &ts);
		ts.tv_sec += g_sched.interval;
		pthread_cond_timedwait(&g_sched.cond, &g_sched.lock, &ts);
	}
	pthread_mutex_unlock(&g_sched.lock);
	return NULL;
}

int scheduler_start(struct db_pool *db) {
	g_sched.db = db;
	g_sched.stopping = false;
	g_sched.interval = settings_get_int(db, "scan_interval_s", MAAT_SCAN_INTERVAL_S);
	if (g_sched.interval < 1) g_sched.interval = MAAT_SCAN_INTERVAL_S;

	pthread_mutex_init(&g_sched.lock, NULL);
	pthread_cond_init(&g_sched.cond, NULL);

	if (pthread_create(&g_sched.thread, NULL, run, NULL) != 0) return -1;
	g_sched.started = true;

	log_info("scan scheduler: every %lds", g_sched.interval);
	return 0;
}

void scheduler_stop(void) {
	if (!g_sched.started) return;

	pthread_mutex_lock(&g_sched.lock);
	g_sched.stopping = true;
	pthread_cond_signal(&g_sched.cond);
	pthread_mutex_unlock(&g_sched.lock);

	pthread_join(g_sched.thread, NULL);
	pthread_mutex_destroy(&g_sched.lock);
	pthread_cond_destroy(&g_sched.cond);
	g_sched.started = false;
}
