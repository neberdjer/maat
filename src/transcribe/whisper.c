// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "whisper.h"

#include "config/config.h"
#include "config/settings.h"
#include "core/const.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/util.h"
#include "db/episodes.h"
#include "db/transcripts.h"
#include "llm/detect.h"
#include "pipeline/pool.h"

#include <json-c/json.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int parse_whisper(const char *path, char **segs_out, char **text_out, double *dur_out) {
	char *buf = NULL;
	if (maat_read_file(path, 0, &buf, NULL) != 0) return -1;

	struct json_object *root = json_tokener_parse(buf);
	free(buf);
	if (!root) return -1;

	struct json_object *tr;
	if (!json_object_object_get_ex(root, "transcription", &tr) ||
		!json_object_is_type(tr, json_type_array)) {
		json_object_put(root);
		return -1;
	}

	struct json_object *segs = json_object_new_array();
	struct maat_buf text = {0};
	double last_to = 0;

	size_t n = json_object_array_length(tr);
	for (size_t i = 0; i < n; i++) {
		struct json_object *item = json_object_array_get_idx(tr, i);
		struct json_object *off, *from, *to, *txt;
		if (!json_object_object_get_ex(item, "offsets", &off)) continue;
		if (!json_object_object_get_ex(off, "from", &from)) continue;
		if (!json_object_object_get_ex(off, "to", &to)) continue;

		double start = json_object_get_int64(from) / 1000.0;
		double end = json_object_get_int64(to) / 1000.0;
		last_to = end;

		const char *t = json_object_object_get_ex(item, "text", &txt)
							? json_object_get_string(txt)
							: "";
		while (*t == ' ')
			t++;

		struct json_object *seg = json_object_new_object();
		json_object_object_add(seg, "start_s", json_object_new_double(start));
		json_object_object_add(seg, "end_s", json_object_new_double(end));
		json_object_object_add(seg, "text", json_object_new_string(t));
		json_object_array_add(segs, seg);

		if (text.len) maat_buf_putc(&text, ' ');
		maat_buf_puts(&text, t);
	}

	maat_buf_putc(&text, '\0');
	*segs_out = strdup(json_object_to_json_string_ext(segs, JSON_C_TO_STRING_PLAIN));
	*text_out = text.data;
	*dur_out = last_to;

	json_object_put(segs);
	json_object_put(root);
	return (*segs_out && *text_out) ? 0 : -1;
}

struct transcribe_job {
	struct db_pool *db;
	long id;
};

static void transcribe_run(void *arg) {
	struct transcribe_job *j = arg;
	struct db_pool *db = j->db;
	long id = j->id;

	if (episodes_claim(db, id) != 1) return;

	char *source = episodes_source(db, id);
	char *wbin = settings_get(db, "whisper_bin", MAAT_WHISPER_BIN);
	char *model = settings_get(db, "whisper_model", NULL);
	char *ffmpeg = settings_get(db, "ffmpeg_bin", MAAT_FFMPEG_BIN);
	char *segs = NULL, *text = NULL;
	char wav[MAAT_PATH_MAX] = "", jsonp[MAAT_PATH_MAX] = "";

	if (!source) {
		episodes_set_error(db, id, "missing source");
		goto cleanup;
	}
	if (!model || !model[0]) {
		episodes_set_error(db, id, "whisper_model setting not configured");
		goto cleanup;
	}

	char work[MAAT_PATH_MAX], base[MAAT_PATH_MAX];
	if (paths_join(work, sizeof work, config()->data_dir, MAAT_WORK_SUBDIR) != 0) {
		episodes_set_error(db, id, "work path too long");
		goto cleanup;
	}
	if (paths_mkdir_p(work) != 0) {
		episodes_set_error(db, id, "cannot create work dir");
		goto cleanup;
	}
	if (snprintf(wav, sizeof wav, "%s/%ld.wav", work, id) >= (int)sizeof wav ||
		snprintf(base, sizeof base, "%s/%ld", work, id) >= (int)sizeof base ||
		snprintf(jsonp, sizeof jsonp, "%s.json", base) >= (int)sizeof jsonp) {
		episodes_set_error(db, id, "work path too long");
		goto cleanup;
	}

	const char *ff[] = {ffmpeg, "-nostdin", "-y", "-i", source, "-ar",
						MAAT_WHISPER_SAMPLE_RATE, "-ac", "1", "-f", "wav", wav, NULL};
	if (maat_run(ff) != 0) {
		episodes_set_error(db, id, "ffmpeg conversion failed");
		goto cleanup;
	}

	const char *wc[] = {wbin, "-m", model, "-f", wav, "-oj", "-of", base, NULL};
	if (maat_run(wc) != 0) {
		episodes_set_error(db, id, "whisper failed");
		goto cleanup;
	}

	double duration = 0;
	if (parse_whisper(jsonp, &segs, &text, &duration) != 0) {
		episodes_set_error(db, id, "transcript parse failed");
		goto cleanup;
	}

	if (transcripts_save(db, id, "before", text, segs) == 0) {
		episodes_finish_transcribe(db, id, duration);
		log_info("transcribed episode %ld (%.1fs)", id, duration);
		detect_submit(db, id);
	} else {
		episodes_set_error(db, id, "could not save transcript");
	}

cleanup:
	if (wav[0]) unlink(wav);
	if (jsonp[0]) unlink(jsonp);
	free(source);
	free(wbin);
	free(model);
	free(ffmpeg);
	free(segs);
	free(text);
}

static void transcribe_free(void *arg) {
	free(arg);
}

void transcribe_submit(struct db_pool *db, long episode_id) {
	struct transcribe_job *j = calloc(1, sizeof *j);
	if (!j) return;
	j->db = db;
	j->id = episode_id;
	pool_submit(POOL_GPU, transcribe_run, j, transcribe_free);
}

static void submit_cb(long id, void *ud) {
	transcribe_submit(ud, id);
}

void transcribe_enqueue_pending(struct db_pool *db) {
	episodes_reset_stuck(db);
	episodes_each_status(db, "pending", submit_cb, db);
}
