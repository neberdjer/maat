// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_AUDIO_CUT_H
#define MAAT_AUDIO_CUT_H

struct db_pool;

void cut_submit(struct db_pool *db, long episode_id);
void cut_enqueue_pending(struct db_pool *db);

#endif
