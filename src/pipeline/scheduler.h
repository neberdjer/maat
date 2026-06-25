// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_PIPELINE_SCHEDULER_H
#define MAAT_PIPELINE_SCHEDULER_H

struct db_pool;

int scheduler_start(struct db_pool *db);
void scheduler_stop(void);

#endif
