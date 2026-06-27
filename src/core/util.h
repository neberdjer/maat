// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_UTIL_H
#define MAAT_UTIL_H

#include <stdbool.h>
#include <stddef.h>

int maat_xasprintf(char **out, const char *fmt, ...) __attribute__((format(printf, 2, 3)));

const char *maat_basename(const char *path);

bool maat_parse_long(const char *s, long *out);

const char *maat_ltoa(char *buf, size_t cap, long v);

bool maat_in_path(const char *bin);
int maat_resolve_in_path(const char *bin, char *out, size_t cap);

int maat_run(const char *const argv[]);
int maat_run_capture(const char *const argv[], char **out);

int maat_read_file(const char *path, size_t max_bytes, char **out, size_t *out_len);

void maat_install_signal_handler(int sig, void (*handler)(int));
void maat_ignore_signal(int sig);

struct maat_buf {
	char *data;
	size_t len;
	size_t cap;
};

int maat_buf_grow(struct maat_buf *b, size_t need);
int maat_buf_putn(struct maat_buf *b, const void *s, size_t n);
int maat_buf_puts(struct maat_buf *b, const char *s);
int maat_buf_putc(struct maat_buf *b, char c);
int maat_buf_printf(struct maat_buf *b, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void maat_buf_free(struct maat_buf *b);

#endif
