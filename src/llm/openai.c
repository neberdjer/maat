// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "backend.h"

#include "core/util.h"
#include "llm/prompt.h"

#include <json-c/json.h>
#include <stdlib.h>
#include <string.h>

static void add_msg(struct json_object *msgs, const char *role, const char *content) {
	struct json_object *m = json_object_new_object();
	json_object_object_add(m, "role", json_object_new_string(role));
	json_object_object_add(m, "content", json_object_new_string(content));
	json_object_array_add(msgs, m);
}

static struct json_object *response_format(void) {
	struct json_object *schema = prompt_schema_obj();
	if (!schema) return NULL;

	struct json_object *js = json_object_new_object();
	json_object_object_add(js, "name", json_object_new_string("ad_segments"));
	json_object_object_add(js, "strict", json_object_new_boolean(1));
	json_object_object_add(js, "schema", schema);

	struct json_object *rf = json_object_new_object();
	json_object_object_add(rf, "type", json_object_new_string("json_schema"));
	json_object_object_add(rf, "json_schema", js);
	return rf;
}

static char *build_body(const struct llm_profile *p, const char *system, const char *user) {
	struct json_object *root = json_object_new_object();
	json_object_object_add(root, "model", json_object_new_string(p->model));

	struct json_object *msgs = json_object_new_array();
	add_msg(msgs, "system", system);
	add_msg(msgs, "user", user);
	json_object_object_add(root, "messages", msgs);
	struct json_object *fmt = response_format();
	if (fmt) json_object_object_add(root, "response_format", fmt);

	char *body = strdup(json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN));
	json_object_put(root);
	return body;
}

static char *parse_text(const char *resp) {
	struct json_object *root = json_tokener_parse(resp);
	if (!root) return NULL;

	struct json_object *choices, *first, *msg, *content;
	char *out = NULL;
	if (json_object_object_get_ex(root, "choices", &choices) &&
		json_object_is_type(choices, json_type_array) &&
		json_object_array_length(choices) >= 1 &&
		(first = json_object_array_get_idx(choices, 0)) &&
		json_object_object_get_ex(first, "message", &msg) &&
		json_object_object_get_ex(msg, "content", &content)) {
		out = strdup(json_object_get_string(content));
	}

	json_object_put(root);
	return out;
}

char *openai_complete(const struct llm_profile *p, const char *system, const char *user,
					  const char **err) {
	if (!p->base_url || !p->base_url[0]) {
		if (err) *err = "openai base_url not set";
		return NULL;
	}

	char *body = build_body(p, system, user);
	char *url = NULL, *h_auth = NULL;
	maat_xasprintf(&url, "%s/v1/chat/completions", p->base_url);

	const char *headers[2];
	size_t nheaders = 0;
	headers[nheaders++] = "content-type: application/json";
	if (p->api_key && p->api_key[0]) {
		maat_xasprintf(&h_auth, "authorization: Bearer %s", p->api_key);
		headers[nheaders++] = h_auth;
	}

	char *out = llm_request(url, headers, nheaders, body, parse_text, "openai", err);

	free(body);
	free(url);
	free(h_auth);
	return out;
}
