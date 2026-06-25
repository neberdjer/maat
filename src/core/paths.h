// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_PATHS_H
#define MAAT_PATHS_H

#include <stddef.h>

const char *paths_default_data_dir(void);
const char *paths_default_public_dir(void);

int paths_mkdir_p(const char *path);

int paths_join(char *out, size_t cap, const char *a, const char *b);

#endif
