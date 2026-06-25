// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_LLM_DETECT_H
#define MAAT_LLM_DETECT_H

struct db_pool;

void detect_submit(struct db_pool *db, long episode_id);
void detect_enqueue_pending(struct db_pool *db);

#endif
