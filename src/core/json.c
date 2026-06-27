// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "json.h"

#include <json-c/json.h>

bool json_get_double(struct json_object *o, const char *key, double *out) {
	struct json_object *v;
	if (!json_object_object_get_ex(o, key, &v)) return false;
	enum json_type t = json_object_get_type(v);
	if (t != json_type_double && t != json_type_int) return false;
	*out = json_object_get_double(v);
	return true;
}

bool json_get_int64(struct json_object *o, const char *key, long *out) {
	struct json_object *v;
	if (!json_object_object_get_ex(o, key, &v) || json_object_get_type(v) != json_type_int)
		return false;
	*out = (long)json_object_get_int64(v);
	return true;
}

bool json_get_bool(struct json_object *o, const char *key, bool *out) {
	struct json_object *v;
	if (!json_object_object_get_ex(o, key, &v) || json_object_get_type(v) != json_type_boolean)
		return false;
	*out = json_object_get_boolean(v);
	return true;
}

const char *json_get_string(struct json_object *o, const char *key) {
	struct json_object *v;
	if (!json_object_object_get_ex(o, key, &v) || json_object_get_type(v) != json_type_string)
		return NULL;
	return json_object_get_string(v);
}
