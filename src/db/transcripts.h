// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_DB_TRANSCRIPTS_H
#define MAAT_DB_TRANSCRIPTS_H

struct db_pool;

int transcripts_save(struct db_pool *db, long episode_id, const char *kind,
					 const char *text, const char *segments_json);

#endif
