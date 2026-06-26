// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_CONFIG_H
#define MAAT_CONFIG_H

#include <stdbool.h>

struct config {
	char *database_url;
	char *bind;
	char *data_dir;
	char *public_dir;
	char *cuts_dir;
	char *allowed_roots;
	char *api_token;
	int port;
	int pool_size;
	bool debug;
	bool color;
};

const char *config_load(void);
const struct config *config(void);
void config_free(void);

char *config_resolve_secret(const char *env_name);

#endif
