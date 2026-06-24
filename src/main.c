// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#define _XOPEN_SOURCE 700

#include <signal.h>

#include "core/log.h"
#include "core/paths.h"
#include "core/util.h"

#ifndef MAAT_VERSION
#define MAAT_VERSION "0.1.0"
#endif

int main(void) {
	log_init(false, false);
	maat_ignore_signal(SIGPIPE);

	const char *data_dir = paths_data_dir();
	if (paths_mkdir_p(data_dir) != 0) {
		die("failed to create data dir: %s", data_dir);
	}

	log_info("maat %s starting", MAAT_VERSION);
	log_info("data dir: %s", data_dir);
	log_warn("server not yet implemented");

	return 0;
}
