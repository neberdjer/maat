// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_HTTP_SERVER_H
#define MAAT_HTTP_SERVER_H

struct db_pool;

int http_serve(struct db_pool *db);

#endif
