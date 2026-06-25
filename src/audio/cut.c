// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "cut.h"

#include "config/config.h"
#include "config/settings.h"
#include "core/const.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/util.h"
#include "db/episodes.h"
#include "db/segments.h"
#include "pipeline/pool.h"

#include <json-c/json.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct cut_job {
	struct db_pool *db;
	long id;
};

struct range {
	double a;
	double b;
};

static const char *source_ext(const char *source) {
	const char *dot = strrchr(maat_basename(source), '.');
	return (dot && dot[1]) ? dot + 1 : MAAT_DEFAULT_AUDIO_EXT;
}

static int part_path(char *buf, size_t cap, const char *dir, size_t i, const char *ext) {
	return snprintf(buf, cap, "%s/%zu.%s", dir, i, ext) >= (int)cap ? -1 : 0;
}

static size_t build_keeps(struct json_object *removed, double duration, struct range **out) {
	size_t nrem = json_object_array_length(removed);
	struct range *rem = nrem ? calloc(nrem, sizeof *rem) : NULL;
	size_t m = 0;
	for (size_t i = 0; rem && i < nrem; i++) {
		struct json_object *seg = json_object_array_get_idx(removed, i);
		struct json_object *s, *e;
		if (!json_object_object_get_ex(seg, "start_s", &s)) continue;
		if (!json_object_object_get_ex(seg, "end_s", &e)) continue;
		double a = json_object_get_double(s), b = json_object_get_double(e);
		if (a < 0) a = 0;
		if (b > duration) b = duration;
		if (b > a) rem[m++] = (struct range){a, b};
	}

	size_t k = 0;
	for (size_t i = 0; i < m; i++) {
		if (k > 0 && rem[i].a <= rem[k - 1].b) {
			if (rem[i].b > rem[k - 1].b) rem[k - 1].b = rem[i].b;
		} else {
			rem[k++] = rem[i];
		}
	}

	struct range *keeps = calloc(k + 1, sizeof *keeps);
	size_t nk = 0;
	double cur = 0;
	for (size_t i = 0; keeps && i < k; i++) {
		if (rem[i].a > cur) keeps[nk++] = (struct range){cur, rem[i].a};
		cur = rem[i].b;
	}
	if (keeps && duration > cur) keeps[nk++] = (struct range){cur, duration};

	free(rem);
	*out = keeps;
	return nk;
}

static int cut_reencode(const char *ffmpeg, const char *src, const char *out,
						const struct range *keeps, size_t nk) {
	struct maat_buf g = {0};
	for (size_t i = 0; i < nk; i++) {
		maat_buf_printf(&g, "[0:a]atrim=start=%.3f:end=%.3f,asetpts=PTS-STARTPTS[k%zu];", keeps[i].a,
						keeps[i].b, i);
	}
	for (size_t i = 0; i < nk; i++)
		maat_buf_printf(&g, "[k%zu]", i);
	maat_buf_printf(&g, "concat=n=%zu:v=0:a=1[out]", nk);
	maat_buf_putc(&g, '\0');

	const char *argv[] = {ffmpeg, "-nostdin", "-y", "-i", src,
						  "-filter_complex", g.data, "-map", "[out]", out, NULL};
	int rc = maat_run(argv);
	maat_buf_free(&g);
	return rc;
}

static int cut_copy(const char *ffmpeg, const char *src, const char *out, const struct range *keeps,
					size_t nk, const char *ext) {
	char dir[MAAT_PATH_MAX], list[MAAT_PATH_MAX];
	if (snprintf(dir, sizeof dir, "%s.parts", out) >= (int)sizeof dir) return -1;
	if (paths_mkdir_p(dir) != 0) return -1;
	if (paths_join(list, sizeof list, dir, "list.txt") != 0) return -1;

	FILE *lf = fopen(list, "w");
	if (!lf) return -1;

	int rc = 0;
	for (size_t i = 0; i < nk; i++) {
		char part[MAAT_PATH_MAX], ss[MAAT_INT_STR_CAP], dur[MAAT_INT_STR_CAP];
		if (part_path(part, sizeof part, dir, i, ext) != 0) {
			rc = -1;
			break;
		}
		snprintf(ss, sizeof ss, "%.3f", keeps[i].a);
		snprintf(dur, sizeof dur, "%.3f", keeps[i].b - keeps[i].a);
		const char *argv[] = {ffmpeg, "-nostdin", "-y", "-ss", ss, "-t", dur,
							  "-i", src, "-c", "copy", part, NULL};
		if (maat_run(argv) != 0) {
			rc = -1;
			break;
		}
		fprintf(lf, "file '%s'\n", part);
	}
	fclose(lf);

	if (rc == 0) {
		const char *argv[] = {ffmpeg, "-nostdin", "-y", "-f", "concat", "-safe", "0",
							  "-i", list, "-c", "copy", out, NULL};
		rc = maat_run(argv);
	}

	for (size_t i = 0; i < nk; i++) {
		char part[MAAT_PATH_MAX];
		if (part_path(part, sizeof part, dir, i, ext) == 0) unlink(part);
	}
	unlink(list);
	rmdir(dir);
	return rc;
}

static void cut_run(void *arg) {
	struct cut_job *j = arg;
	struct db_pool *db = j->db;
	long id = j->id;

	if (episodes_claim_cut(db, id) != 1) return;

	char *mode = episodes_ad_mode(db, id);
	char *source = episodes_source(db, id);
	char *method = settings_get(db, "cut_method", MAAT_CUT_METHOD);
	char *ffmpeg = settings_get(db, "ffmpeg_bin", MAAT_FFMPEG_BIN);
	struct json_object *removed = NULL;
	struct range *keeps = NULL;
	char outdir[MAAT_PATH_MAX], out[MAAT_PATH_MAX] = "";

	if (!source) {
		episodes_set_error(db, id, "missing source");
		goto cleanup;
	}
	if (mode && strcmp(mode, "markers") == 0) {
		episodes_set_error(db, id, "markers mode not yet implemented");
		goto cleanup;
	}

	double duration = episodes_duration(db, id);
	if (duration <= 0) {
		episodes_set_error(db, id, "episode duration unknown");
		goto cleanup;
	}

	removed = segments_removed(db, id);
	size_t nk = build_keeps(removed, duration, &keeps);
	if (nk == 0) {
		episodes_set_error(db, id, "nothing to keep after cut");
		goto cleanup;
	}

	if (paths_join(outdir, sizeof outdir, config()->data_dir, MAAT_OUTPUT_SUBDIR) != 0 ||
		paths_mkdir_p(outdir) != 0) {
		episodes_set_error(db, id, "cannot create output dir");
		goto cleanup;
	}
	const char *ext = source_ext(source);
	if (snprintf(out, sizeof out, "%s/%ld.%s", outdir, id, ext) >= (int)sizeof out) {
		episodes_set_error(db, id, "output path too long");
		goto cleanup;
	}

	int rc = (method && strcmp(method, "copy") == 0) ? cut_copy(ffmpeg, source, out, keeps, nk, ext)
													 : cut_reencode(ffmpeg, source, out, keeps, nk);
	if (rc != 0) {
		episodes_set_error(db, id, "ffmpeg cut failed");
		goto cleanup;
	}

	double out_dur = 0;
	for (size_t i = 0; i < nk; i++)
		out_dur += keeps[i].b - keeps[i].a;
	episodes_finish_cut(db, id, out, out_dur);
	log_info("cut episode %ld: removed %zu segment(s) -> %.1fs", id,
			 (size_t)json_object_array_length(removed), out_dur);

cleanup:
	free(mode);
	free(source);
	free(method);
	free(ffmpeg);
	free(keeps);
	json_object_put(removed);
}

static void cut_free(void *arg) {
	free(arg);
}

void cut_submit(struct db_pool *db, long episode_id) {
	struct cut_job *j = calloc(1, sizeof *j);
	if (!j) return;
	j->id = episode_id;
	j->db = db;
	pool_submit(POOL_CUT, cut_run, j, cut_free);
}

static void submit_cb(long id, void *ud) {
	cut_submit(ud, id);
}

void cut_enqueue_pending(struct db_pool *db) {
	episodes_reset_stuck_cut(db);
	episodes_each_status(db, "processing", submit_cb, db);
}
