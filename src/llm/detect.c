// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "detect.h"

#include "audio/cut.h"
#include "core/log.h"
#include "db/episodes.h"
#include "db/llm_profiles.h"
#include "db/segments.h"
#include "db/transcripts.h"
#include "llm/prompt.h"
#include "llm/provider.h"
#include "pipeline/pool.h"

#include <json-c/json.h>
#include <stdlib.h>

struct detect_job {
	struct db_pool *db;
	long id;
};

static int write_spans(struct db_pool *db, long id, const struct ad_span *spans, size_t n,
					   double duration) {
	segments_clear(db, id);

	int written = 0;
	for (size_t i = 0; i < n; i++) {
		double start = spans[i].start < 0 ? 0 : spans[i].start;
		double end = spans[i].end;
		if (duration > 0 && end > duration) end = duration;
		if (end <= start) continue;
		if (segments_insert(db, id, start, end, spans[i].confidence, spans[i].reason) == 0)
			written++;
	}
	return written;
}

static void detect_run(void *arg) {
	struct detect_job *j = arg;
	struct db_pool *db = j->db;
	long id = j->id;

	if (episodes_claim_detect(db, id) != 1) return;

	struct llm_profile *profile = llm_profiles_resolve(db, id);
	struct json_object *segs = transcripts_segments(db, id, "before");
	struct ad_span *spans = NULL;
	size_t nspans = 0;
	char *user = NULL, *reply = NULL;

	if (!profile) {
		episodes_set_error(db, id, "no llm profile configured");
		goto cleanup;
	}
	if (!segs) {
		episodes_set_error(db, id, "no transcript to analyze");
		goto cleanup;
	}

	user = prompt_build_user(segs);
	const char *err = NULL;
	reply = provider_complete(profile, prompt_system(), user, &err);
	if (!reply) {
		episodes_set_error(db, id, err ? err : "llm request failed");
		goto cleanup;
	}
	if (prompt_parse(reply, &spans, &nspans) != 0) {
		episodes_set_error(db, id, "could not parse llm response");
		goto cleanup;
	}

	int written = write_spans(db, id, spans, nspans, episodes_duration(db, id));
	if (written > 0) {
		log_info("detected %d ad segment(s) in episode %ld", written, id);
		cut_submit(db, id);
	} else {
		episodes_set_done(db, id);
		log_info("no ads in episode %ld", id);
	}

cleanup:
	llm_profile_free(profile);
	json_object_put(segs);
	prompt_spans_free(spans, nspans);
	free(user);
	free(reply);
}

static void detect_free(void *arg) {
	free(arg);
}

void detect_submit(struct db_pool *db, long episode_id) {
	struct detect_job *j = calloc(1, sizeof *j);
	if (!j) return;
	j->db = db;
	j->id = episode_id;
	pool_submit(POOL_GENERAL, detect_run, j, detect_free);
}

static void submit_cb(long id, void *ud) {
	detect_submit(ud, id);
}

void detect_enqueue_pending(struct db_pool *db) {
	episodes_reset_stuck_detect(db);
	episodes_each_status(db, "detecting", submit_cb, db);
}
