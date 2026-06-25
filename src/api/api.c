// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "api.h"

#include "api/episodes.h"
#include "api/feeds.h"
#include "api/health.h"
#include "api/watch_dirs.h"
#include "vendor/civetweb/civetweb.h"

void api_register(struct mg_context *ctx, struct db_pool *db) {
	mg_set_request_handler(ctx, "/api/v1/health", health_handler, NULL);
	mg_set_request_handler(ctx, ROUTE_EPISODES, episodes_handler, db);
	mg_set_request_handler(ctx, "/api/v1/watch_dirs", watch_dirs_handler, db);
	mg_set_request_handler(ctx, ROUTE_FEEDS, feeds_handler, db);
}
