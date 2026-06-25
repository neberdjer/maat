// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_PIPELINE_JOB_H
#define MAAT_PIPELINE_JOB_H

struct job {
	void (*run)(void *arg);
	void *arg;
	void (*free_arg)(void *arg);
	struct job *next;
};

#endif
