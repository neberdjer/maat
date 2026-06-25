// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_API_H
#define MAAT_API_H

struct mg_context;
struct db_pool;

void api_register(struct mg_context *ctx, struct db_pool *db);

#endif
