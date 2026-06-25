// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_PIPELINE_JOB_H
#define MAAT_PIPELINE_JOB_H

#include <stdbool.h>

enum job_type {
	JOB_SCAN_DIR,
};

struct job {
	enum job_type type;
	long watch_dir_id;
	char *path;
	bool recursive;
	struct job *next;
};

#endif
