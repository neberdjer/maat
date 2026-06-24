// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_CONFIG_H
#define MAAT_CONFIG_H

#include <stdbool.h>

struct config {
	char *database_url;
	char *bind;
	int port;
	char *data_dir;
	int pool_size;
	bool debug;
};

const char *config_load_env(struct config *cfg);
void config_free(struct config *cfg);

#endif
