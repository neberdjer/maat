// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "backend.h"

#include "core/const.h"
#include "core/util.h"
#include "llm/prompt.h"

#include <json-c/json.h>
#include <stdlib.h>
#include <string.h>

#define ANTHROPIC_TOOL "report_ads"

static void add_tool(struct json_object *root) {
	struct json_object *schema = prompt_schema_obj();
	if (!schema) return;

	struct json_object *tool = json_object_new_object();
	json_object_object_add(tool, "name", json_object_new_string(ANTHROPIC_TOOL));
	json_object_object_add(tool, "description",
						   json_object_new_string("Report the detected advertisement segments."));
	json_object_object_add(tool, "input_schema", schema);

	struct json_object *tools = json_object_new_array();
	json_object_array_add(tools, tool);
	json_object_object_add(root, "tools", tools);

	struct json_object *choice = json_object_new_object();
	json_object_object_add(choice, "type", json_object_new_string("tool"));
	json_object_object_add(choice, "name", json_object_new_string(ANTHROPIC_TOOL));
	json_object_object_add(root, "tool_choice", choice);
}

static char *build_body(const struct llm_profile *p, const char *system, const char *user) {
	struct json_object *root = json_object_new_object();
	json_object_object_add(root, "model", json_object_new_string(p->model));
	json_object_object_add(root, "max_tokens", json_object_new_int(MAAT_LLM_MAX_TOKENS));
	json_object_object_add(root, "system", json_object_new_string(system));

	struct json_object *msgs = json_object_new_array();
	struct json_object *msg = json_object_new_object();
	json_object_object_add(msg, "role", json_object_new_string("user"));
	json_object_object_add(msg, "content", json_object_new_string(user));
	json_object_array_add(msgs, msg);
	json_object_object_add(root, "messages", msgs);

	add_tool(root);

	char *body = strdup(json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN));
	json_object_put(root);
	return body;
}

static char *parse_text(const char *resp) {
	struct json_object *root = json_tokener_parse(resp);
	if (!root) return NULL;

	struct json_object *content;
	char *out = NULL;
	if (json_object_object_get_ex(root, "content", &content) &&
		json_object_is_type(content, json_type_array)) {
		struct maat_buf b = {0};
		size_t n = json_object_array_length(content);
		for (size_t i = 0; i < n; i++) {
			struct json_object *block = json_object_array_get_idx(content, i);
			struct json_object *input, *text;
			if (json_object_object_get_ex(block, "input", &input)) {
				out = strdup(json_object_to_json_string_ext(input, JSON_C_TO_STRING_PLAIN));
				break;
			}
			if (json_object_object_get_ex(block, "text", &text)) {
				maat_buf_puts(&b, json_object_get_string(text));
			}
		}
		if (out) {
			maat_buf_free(&b);
		} else {
			maat_buf_putc(&b, '\0');
			out = b.data;
		}
	}

	json_object_put(root);
	return out;
}

char *anthropic_complete(const struct llm_profile *p, const char *system, const char *user,
						 const char **err) {
	if (!p->api_key || !p->api_key[0]) {
		if (err) *err = "anthropic api key not set";
		return NULL;
	}

	char *body = build_body(p, system, user);
	char *url = NULL, *h_key = NULL;
	maat_xasprintf(&url, "%s/v1/messages", p->base_url ? p->base_url : MAAT_ANTHROPIC_URL);
	maat_xasprintf(&h_key, "x-api-key: %s", p->api_key);
	const char *headers[] = {h_key, "anthropic-version: " MAAT_ANTHROPIC_VERSION,
							 "content-type: application/json"};

	char *out = llm_request(url, headers, 3, body, parse_text, "anthropic", err);

	free(body);
	free(url);
	free(h_key);
	return out;
}
