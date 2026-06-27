// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "probe.h"

#include "core/log.h"

#include <magic.h>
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
