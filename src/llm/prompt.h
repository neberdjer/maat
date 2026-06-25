// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_LLM_PROMPT_H
#define MAAT_LLM_PROMPT_H

#include <stddef.h>

struct json_object;

struct ad_span {
	double start;
	double end;
	double confidence;
	char *reason;
};

const char *prompt_system(void);
const char *prompt_schema(void);
struct json_object *prompt_schema_obj(void);
char *prompt_build_user(struct json_object *segments);
int prompt_parse(const char *text, struct ad_span **out, size_t *count);
void prompt_spans_free(struct ad_span *spans, size_t count);

#endif
