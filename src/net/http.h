// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_NET_HTTP_H
#define MAAT_NET_HTTP_H

#include <stdbool.h>
#include <stddef.h>

struct maat_buf;

int http_post(const char *url, const char *const *headers, size_t nheaders,
			  const char *body, struct maat_buf *resp, long *status);

int http_get(const char *url, struct maat_buf *resp, long *status, bool allow_private);
int http_get_file(const char *url, const char *path, long *status, bool allow_private);

#endif
