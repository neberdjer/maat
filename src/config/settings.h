// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_SETTINGS_H
#define MAAT_SETTINGS_H

struct db_pool;

char *settings_get(struct db_pool *p, const char *key, const char *fallback);

long settings_get_int(struct db_pool *p, const char *key, long fallback);

int settings_set(struct db_pool *p, const char *key, const char *value);

#endif
