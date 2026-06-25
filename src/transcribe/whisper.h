// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_TRANSCRIBE_WHISPER_H
#define MAAT_TRANSCRIBE_WHISPER_H

struct db_pool;

void transcribe_submit(struct db_pool *db, long episode_id);
void transcribe_enqueue_pending(struct db_pool *db);

#endif
