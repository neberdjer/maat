// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "probe.h"

#include "core/log.h"
#include "core/util.h"

#include <magic.h>
#include <stdlib.h>
#include <string.h>

static _Thread_local magic_t t_magic;
static _Thread_local bool t_tried;

bool probe_is_audio(const char *path) {
	if (!t_tried) {
		t_tried = true;
		t_magic = magic_open(MAGIC_MIME_TYPE);
		if (t_magic && magic_load(t_magic, NULL) != 0) {
			magic_close(t_magic);
			t_magic = NULL;
		}
		if (!t_magic) log_warn("probe: libmagic unavailable; audio content checks disabled");
	}

	if (!t_magic) return true;

	const char *mime = magic_file(t_magic, path);
	return mime && strncmp(mime, "audio/", 6) == 0;
}

double probe_duration(const char *ffprobe, const char *path) {
	const char *argv[] = {ffprobe, "-v", "error", "-show_entries", "format=duration",
						  "-of", "default=nw=1:nokey=1", path, NULL};
	char *out = NULL;
	double d = 0;
	if (maat_run_capture(argv, &out) == 0 && out) d = atof(out);
	free(out);
	return d;
}

long probe_bitrate(const char *ffprobe, const char *path) {
	const char *argv[] = {ffprobe, "-v", "error", "-select_streams",
						  "a:0", "-show_entries", "stream=bit_rate",
						  "-of", "default=nw=1:nokey=1", path, NULL};
	char *out = NULL;
	long b = 0;
	if (maat_run_capture(argv, &out) == 0 && out) {
		long v = atol(out);
		if (v > 0) b = v;
	}
	free(out);
	return b;
}
