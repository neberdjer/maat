// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "probe.h"

#include <magic.h>
#include <string.h>

bool probe_is_audio(const char *path) {
	magic_t m = magic_open(MAGIC_MIME_TYPE);
	if (!m) return true;
	if (magic_load(m, NULL) != 0) {
		magic_close(m);
		return true;
	}

	const char *mime = magic_file(m, path);
	bool ok = mime && strncmp(mime, "audio/", 6) == 0;
	magic_close(m);
	return ok;
}
