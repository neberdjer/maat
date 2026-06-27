// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "cut.h"

#include "audio/probe.h"
#include "config/config.h"
#include "config/settings.h"
#include "core/const.h"
#include "core/json.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/util.h"
#include "db/episodes.h"
#include "db/segments.h"
#include "db/transcripts.h"
#include "pipeline/pool.h"

#include <json-c/json.h>
#include <stdbool.h>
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

static bool span_at(struct json_object *removed, size_t i, long *id, double *a, double *b) {
	struct json_object *seg = json_object_array_get_idx(removed, i);
	if (!json_get_double(seg, "start_s", a) || !json_get_double(seg, "end_s", b)) return false;
	if (id && !json_get_int64(seg, "id", id)) return false;
	return true;
}

static int extract_range(const char *ffmpeg, const char *src, double a, double b,
						 const char *dst) {
	char ss[MAAT_INT_STR_CAP], dur[MAAT_INT_STR_CAP];
	snprintf(ss, sizeof ss, "%.3f", a);
	snprintf(dur, sizeof dur, "%.3f", b - a);
	const char *argv[] = {ffmpeg, "-nostdin", "-y", "-ss", ss, "-t",
						  dur, "-i", src, "-c", "copy", dst,
						  NULL};
	return maat_run(argv);
}

static size_t build_keeps(struct json_object *removed, double duration, struct range **out) {
	size_t nrem = json_object_array_length(removed);
	struct range *rem = nrem ? calloc(nrem, sizeof *rem) : NULL;
	size_t m = 0;
	for (size_t i = 0; rem && i < nrem; i++) {
		double a, b;
		if (!span_at(removed, i, NULL, &a, &b)) continue;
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
						const struct range *keeps, size_t nk, long bitrate) {
	struct maat_buf g = {0};
	for (size_t i = 0; i < nk; i++) {
		maat_buf_printf(&g, "[0:a]atrim=start=%.3f:end=%.3f,asetpts=PTS-STARTPTS[k%zu];", keeps[i].a,
						keeps[i].b, i);
	}
	for (size_t i = 0; i < nk; i++)
		maat_buf_printf(&g, "[k%zu]", i);
	maat_buf_printf(&g, "concat=n=%zu:v=0:a=1[out]", nk);
	maat_buf_putc(&g, '\0');

	char bstr[MAAT_INT_STR_CAP];
	const char *argv[16];
	size_t n = 0;
	argv[n++] = ffmpeg;
	argv[n++] = "-nostdin";
	argv[n++] = "-y";
	argv[n++] = "-i";
	argv[n++] = src;
	argv[n++] = "-filter_complex";
	argv[n++] = g.data;
	argv[n++] = "-map";
	argv[n++] = "[out]";
	if (bitrate > 0) {
		snprintf(bstr, sizeof bstr, "%ld", bitrate);
		argv[n++] = "-b:a";
		argv[n++] = bstr;
	}
	argv[n++] = out;
	argv[n] = NULL;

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
		char part[MAAT_PATH_MAX];
		if (part_path(part, sizeof part, dir, i, ext) != 0) {
			rc = -1;
			break;
		}
		if (extract_range(ffmpeg, src, keeps[i].a, keeps[i].b, part) != 0) {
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

static int cut_markers(const char *ffmpeg, const char *src, const char *out,
					   struct json_object *removed) {
	char meta[MAAT_PATH_MAX];
	if (snprintf(meta, sizeof meta, "%s.meta", out) >= (int)sizeof meta) return -1;

	FILE *f = fopen(meta, "w");
	if (!f) return -1;
	fputs(";FFMETADATA1\n", f);
	size_t n = json_object_array_length(removed);
	for (size_t i = 0; i < n; i++) {
		double a, b;
		if (!span_at(removed, i, NULL, &a, &b)) continue;
		fprintf(f, "[CHAPTER]\nTIMEBASE=1/1000\nSTART=%ld\nEND=%ld\ntitle=%s\n", (long)(a * 1000),
				(long)(b * 1000), MAAT_AD_CHAPTER_TITLE);
	}
	fclose(f);

	const char *argv[] = {ffmpeg, "-nostdin", "-y", "-i", src, "-i", meta, "-map",
						  "0", "-map_metadata", "1", "-codec", "copy", out, NULL};
	int rc = maat_run(argv);
	unlink(meta);
	return rc;
}

static void archive_cuts(const char *ffmpeg, struct db_pool *db, long id, const char *src,
						 struct json_object *removed, const char *ext) {
	const struct config *cfg = config();
	if (!cfg->cuts_dir) return;

	char dir[MAAT_PATH_MAX];
	if (snprintf(dir, sizeof dir, "%s/%ld", cfg->cuts_dir, id) >= (int)sizeof dir) return;
	if (paths_mkdir_p(dir) != 0) {
		log_warn("cut archive: cannot create %s", dir);
		return;
	}

	size_t n = json_object_array_length(removed);
	for (size_t i = 0; i < n; i++) {
		long seg_id;
		double a, b;
		if (!span_at(removed, i, &seg_id, &a, &b)) continue;

		char path[MAAT_PATH_MAX];
		if (snprintf(path, sizeof path, "%s/%ld.%s", dir, seg_id, ext) >= (int)sizeof path) continue;

		if (extract_range(ffmpeg, src, a, b, path) == 0) {
			segments_set_cut_path(db, seg_id, path);
		} else {
			log_warn("cut archive: failed to extract segment %ld", seg_id);
		}
	}
}

static void save_after_transcript(struct db_pool *db, long id, const struct range *keeps,
								  size_t nk) {
	struct json_object *before = transcripts_segments(db, id, "before");
	if (!before || !json_object_is_type(before, json_type_array)) {
		json_object_put(before);
		return;
	}

	struct json_object *after = json_object_new_array();
	struct maat_buf text = {0};

	size_t nseg = json_object_array_length(before);
	for (size_t s = 0; s < nseg; s++) {
		struct json_object *seg = json_object_array_get_idx(before, s);
		double bs, be;
		if (!json_get_double(seg, "start_s", &bs) || !json_get_double(seg, "end_s", &be)) continue;
		double mid = (bs + be) / 2.0;
		const char *t = json_get_string(seg, "text");
		if (!t) t = "";

		double pref = 0, os = 0, oe = 0;
		bool kept = false;
		for (size_t i = 0; i < nk; i++) {
			if (mid >= keeps[i].a && mid < keeps[i].b) {
				double cs = bs < keeps[i].a ? keeps[i].a : bs;
				double ce = be > keeps[i].b ? keeps[i].b : be;
				os = pref + (cs - keeps[i].a);
				oe = pref + (ce - keeps[i].a);
				kept = true;
				break;
			}
			pref += keeps[i].b - keeps[i].a;
		}
		if (!kept) continue;

		transcripts_seg_append(after, &text, os, oe, t);
	}
	maat_buf_putc(&text, '\0');

	transcripts_save(db, id, "after", text.data ? text.data : "",
					 json_object_to_json_string_ext(after, JSON_C_TO_STRING_PLAIN));

	maat_buf_free(&text);
	json_object_put(after);
	json_object_put(before);
}

static void cut_run(void *arg) {
	struct cut_job *j = arg;
	struct db_pool *db = j->db;
	long id = j->id;

	if (episodes_claim_cut(db, id) != 1) return;

	char *mode = episodes_ad_mode(db, id);
	char *source = episodes_source(db, id);
	char *method = NULL;
	char *ffmpeg = settings_get(db, "ffmpeg_bin", MAAT_FFMPEG_BIN);
	struct json_object *removed = NULL;
	struct range *keeps = NULL;
	char outdir[MAAT_PATH_MAX], out[MAAT_PATH_MAX] = "";

	if (!source) {
		episodes_set_error(db, id, "missing source");
		goto cleanup;
	}

	double duration = episodes_duration(db, id);
	if (duration <= 0) {
		episodes_set_error(db, id, "episode duration unknown");
		goto cleanup;
	}

	removed = segments_removed(db, id);
	size_t nrem = json_object_array_length(removed);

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

	if (mode && strcmp(mode, "markers") == 0) {
		if (cut_markers(ffmpeg, source, out, removed) != 0) {
			episodes_set_error(db, id, "ffmpeg markers failed");
			goto cleanup;
		}
		struct range full = {0, duration};
		save_after_transcript(db, id, &full, 1);
		episodes_finish_cut(db, id, out, duration);
		log_info("marked %zu ad chapter(s) in episode %ld", nrem, id);
		goto cleanup;
	}

	method = settings_get(db, "cut_method", MAAT_CUT_METHOD);
	size_t nk = build_keeps(removed, duration, &keeps);
	if (nk == 0) {
		episodes_set_error(db, id, "nothing to keep after cut");
		goto cleanup;
	}

	int rc;
	if (method && strcmp(method, "copy") == 0) {
		rc = cut_copy(ffmpeg, source, out, keeps, nk, ext);
	} else {
		char *ffprobe = settings_get(db, "ffprobe_bin", MAAT_FFPROBE_BIN);
		long bitrate = probe_bitrate(ffprobe, source);
		free(ffprobe);
		rc = cut_reencode(ffmpeg, source, out, keeps, nk, bitrate);
	}
	if (rc != 0) {
		episodes_set_error(db, id, "ffmpeg cut failed");
		goto cleanup;
	}

	archive_cuts(ffmpeg, db, id, source, removed, ext);
	save_after_transcript(db, id, keeps, nk);

	double out_dur = 0;
	for (size_t i = 0; i < nk; i++)
		out_dur += keeps[i].b - keeps[i].a;
	episodes_finish_cut(db, id, out, out_dur);
	log_info("cut episode %ld: removed %zu segment(s) -> %.1fs", id, nrem, out_dur);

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
