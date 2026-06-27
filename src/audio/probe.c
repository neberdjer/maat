// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "probe.h"

#include "core/log.h"
#include "core/util.h"

#include <magic.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

static pthread_key_t magic_key;
static pthread_once_t magic_once = PTHREAD_ONCE_INIT;
static _Thread_local bool magic_failed;

static void magic_dtor(void *m) {
	magic_close((magic_t)m);
}

static void magic_make_key(void) {
	pthread_key_create(&magic_key, magic_dtor);
}

bool probe_is_audio(const char *path) {
	pthread_once(&magic_once, magic_make_key);

	magic_t m = pthread_getspecific(magic_key);
	if (!m) {
		if (magic_failed) return true;
		m = magic_open(MAGIC_MIME_TYPE);
		if (m && magic_load(m, NULL) != 0) {
			magic_close(m);
			m = NULL;
		}
		if (!m) {
			magic_failed = true;
			log_warn("probe: libmagic unavailable; audio content checks disabled");
			return true;
		}
		pthread_setspecific(magic_key, m);
	}

	const char *mime = magic_file(m, path);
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
