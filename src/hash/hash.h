// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_HASH_H
#define MAAT_HASH_H

#include <stddef.h>

int hash_file_sha256(const char *path, char *out);
void hash_sha256_hex(const void *data, size_t len, char *out);

#endif
