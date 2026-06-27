// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_CORE_JSON_H
#define MAAT_CORE_JSON_H

#include <stdbool.h>

struct json_object;

// typed field accessors: return false / NULL when the key is absent or has the
// wrong type, so callers skip the get_ex + type-check + getter boilerplate.
bool json_get_double(struct json_object *o, const char *key, double *out);
bool json_get_int64(struct json_object *o, const char *key, long *out);
bool json_get_bool(struct json_object *o, const char *key, bool *out);
const char *json_get_string(struct json_object *o, const char *key);

#endif
