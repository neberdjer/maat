// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_CONST_H
#define MAAT_CONST_H

#ifndef MAAT_VERSION
#define MAAT_VERSION "0.1.0"
#endif

// path and filesystem
#define MAAT_PATH_MAX 4096
#define MAAT_DIR_MODE 0755
#define MAAT_DATA_SUBDIR "data"
#define MAAT_PUBLIC_SUBDIR "public"
#define MAAT_INDEX_FILE "views/index.html"
#define MAAT_ENV_FILE_DEFAULT ".env"

// io buffers
#define MAAT_READ_CHUNK (64u * 1024)
#define MAAT_BUF_MIN_CAP 256u

// network and database
#define MAAT_DEFAULT_BIND "0.0.0.0"
#define MAAT_DEFAULT_PORT 8080
#define MAAT_HTTP_THREADS 16
#define MAAT_DB_POOL_SIZE 8
#define MAAT_DB_POOL_MAX 1024

#endif
