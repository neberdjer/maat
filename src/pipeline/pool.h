// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_PIPELINE_POOL_H
#define MAAT_PIPELINE_POOL_H

int pool_start(int workers);
void pool_stop(void);

void pool_submit(void (*run)(void *arg), void *arg, void (*free_arg)(void *arg));

#endif
