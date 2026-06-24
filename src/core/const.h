// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_CONST_H
#define MAAT_CONST_H

// path and filesystem
#define MAAT_PATH_MAX 4096
#define MAAT_DIR_MODE 0755
#define MAAT_DATA_SUBDIR "data"

// io buffers
#define MAAT_READ_CHUNK (64u * 1024)
#define MAAT_BUF_MIN_CAP 256u

// network and database
#define MAAT_DEFAULT_BIND "0.0.0.0"
#define MAAT_DEFAULT_PORT 8080
#define MAAT_DB_POOL_SIZE 8
#define MAAT_DB_POOL_MAX 1024

#endif
