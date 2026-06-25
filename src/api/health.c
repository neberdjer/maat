// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "health.h"

#include "api/respond.h"
#include "core/const.h"

#include <json-c/json.h>

int health_handler(struct mg_connection *conn, void *cbdata) {
	(void)cbdata;
	struct json_object *data = json_object_new_object();
	json_object_object_add(data, "version", json_object_new_string(MAAT_VERSION));
	return send_ok(conn, data);
}
