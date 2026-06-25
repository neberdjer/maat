// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_API_FEEDS_H
#define MAAT_API_FEEDS_H

#define ROUTE_FEEDS "/api/v1/feeds"

struct mg_connection;

int feeds_handler(struct mg_connection *conn, void *cbdata);

#endif
