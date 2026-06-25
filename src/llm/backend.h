// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_LLM_BACKEND_H
#define MAAT_LLM_BACKEND_H

#include "llm/provider.h"

#include <stddef.h>

char *anthropic_complete(const struct llm_profile *p, const char *system, const char *user,
						 const char **err);
char *openai_complete(const struct llm_profile *p, const char *system, const char *user,
					  const char **err);

char *llm_request(const char *url, const char *const *headers, size_t nheaders, const char *body,
				  char *(*parse)(const char *resp), const char *tag, const char **err);

#endif
