// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_API_EPISODES_H
#define MAAT_API_EPISODES_H

#define ROUTE_EPISODES "/api/v1/episodes"

struct mg_connection;

int episodes_handler(struct mg_connection *conn, void *cbdata);

#endif
