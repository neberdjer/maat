// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_LLM_PROVIDER_H
#define MAAT_LLM_PROVIDER_H

struct llm_profile {
	char *name;
	char *provider;
	char *model;
	char *base_url;
	char *api_key;
};

char *provider_complete(const struct llm_profile *p, const char *system, const char *user,
						const char **err);

#endif
