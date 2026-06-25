// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_API_HEALTH_H
#define MAAT_API_HEALTH_H

struct mg_connection;

int health_handler(struct mg_connection *conn, void *cbdata);

#endif
