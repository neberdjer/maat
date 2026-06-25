// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_DB_LLM_PROFILES_H
#define MAAT_DB_LLM_PROFILES_H

struct db_pool;
struct llm_profile;

struct llm_profile *llm_profiles_resolve(struct db_pool *db, long episode_id);
void llm_profile_free(struct llm_profile *p);

#endif
