// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "prompt.h"

#include "core/util.h"

#include <json-c/json.h>
#include <stdlib.h>
#include <string.h>

const char *prompt_system(void) {
	return "You detect advertisements and sponsor segments in podcast transcripts. "
		   "You are given a timestamped transcript; each line is \"[start-end] text\" "
		   "with times in seconds. Identify every contiguous span that is an advertisement, "
		   "sponsor read, promo, or commercial rather than the actual show content. "
		   "Return ONLY a JSON object {\"segments\": [...]}, with no prose and no code fences. "
		   "Each element of segments must be {\"start\": number, \"end\": number, "
		   "\"confidence\": number between 0 and 1, \"reason\": short string}. "
		   "Use timestamps drawn from the transcript. If there are no ads, return "
		   "{\"segments\": []}.";
}

const char *prompt_schema(void) {
	return "{\"type\":\"object\",\"additionalProperties\":false,"
		   "\"required\":[\"segments\"],\"properties\":{\"segments\":{\"type\":\"array\","
		   "\"items\":{\"type\":\"object\",\"additionalProperties\":false,"
		   "\"required\":[\"start\",\"end\",\"confidence\",\"reason\"],\"properties\":{"
		   "\"start\":{\"type\":\"number\"},\"end\":{\"type\":\"number\"},"
		   "\"confidence\":{\"type\":\"number\"},\"reason\":{\"type\":\"string\"}}}}}}";
}

struct json_object *prompt_schema_obj(void) {
	return json_tokener_parse(prompt_schema());
}

char *prompt_build_user(struct json_object *segments) {
	struct maat_buf b = {0};
	size_t n = json_object_is_type(segments, json_type_array) ? json_object_array_length(segments)
															  : 0;
	for (size_t i = 0; i < n; i++) {
		struct json_object *seg = json_object_array_get_idx(segments, i);
		struct json_object *start, *end, *text;
		if (!json_object_object_get_ex(seg, "start_s", &start)) continue;
		if (!json_object_object_get_ex(seg, "end_s", &end)) continue;
		const char *t = json_object_object_get_ex(seg, "text", &text)
							? json_object_get_string(text)
							: "";
		maat_buf_printf(&b, "[%.1f-%.1f] %s\n", json_object_get_double(start),
						json_object_get_double(end), t);
	}
	maat_buf_putc(&b, '\0');
	return b.data ? b.data : strdup("");
}

static struct json_object *as_spans(struct json_object *root) {
	if (!root) return NULL;
	if (json_object_is_type(root, json_type_array)) return json_object_get(root);

	struct json_object *segs;
	if (json_object_is_type(root, json_type_object) &&
		json_object_object_get_ex(root, "segments", &segs) &&
		json_object_is_type(segs, json_type_array)) {
		return json_object_get(segs);
	}
	return NULL;
}

static struct json_object *extract_array(const char *text) {
	struct json_object *root = json_tokener_parse(text);
	struct json_object *spans = as_spans(root);
	json_object_put(root);
	if (spans) return spans;

	const char *open = strchr(text, '[');
	const char *close = strrchr(text, ']');
	if (!open || !close || close < open) return NULL;

	size_t len = (size_t)(close - open) + 1;
	char *slice = malloc(len + 1);
	if (!slice) return NULL;
	memcpy(slice, open, len);
	slice[len] = '\0';

	struct json_object *arr = json_tokener_parse(slice);
	free(slice);
	if (arr && !json_object_is_type(arr, json_type_array)) {
		json_object_put(arr);
		return NULL;
	}
	return arr;
}

int prompt_parse(const char *text, struct ad_span **out, size_t *count) {
	*out = NULL;
	*count = 0;
	if (!text) return -1;

	struct json_object *arr = extract_array(text);
	if (!arr) return -1;

	size_t n = json_object_array_length(arr);
	struct ad_span *spans = n ? calloc(n, sizeof *spans) : NULL;
	size_t m = 0;
	for (size_t i = 0; spans && i < n; i++) {
		struct json_object *s = json_object_array_get_idx(arr, i);
		struct json_object *start, *end, *conf, *reason;
		if (!json_object_object_get_ex(s, "start", &start)) continue;
		if (!json_object_object_get_ex(s, "end", &end)) continue;

		spans[m].start = json_object_get_double(start);
		spans[m].end = json_object_get_double(end);
		spans[m].confidence = json_object_object_get_ex(s, "confidence", &conf)
								  ? json_object_get_double(conf)
								  : 0;
		const char *rs = json_object_object_get_ex(s, "reason", &reason)
							 ? json_object_get_string(reason)
							 : NULL;
		spans[m].reason = rs ? strdup(rs) : NULL;
		m++;
	}

	json_object_put(arr);
	*out = spans;
	*count = m;
	return 0;
}

void prompt_spans_free(struct ad_span *spans, size_t count) {
	for (size_t i = 0; i < count; i++)
		free(spans[i].reason);
	free(spans);
}
