// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_PIPELINE_POOL_H
#define MAAT_PIPELINE_POOL_H

enum pool_lane {
	POOL_GENERAL,
	POOL_GPU,
	POOL_CUT,
	POOL_NET,
	POOL_LANE_COUNT,
};

int pool_start(int workers);
void pool_stop(void);

void pool_submit(enum pool_lane lane, void (*run)(void *arg), void *arg,
				 void (*free_arg)(void *arg));

#endif
