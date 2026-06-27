// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "util.h"

#include "const.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

int maat_xasprintf(char **out, const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (n < 0) return -1;

	char *buf = malloc((size_t)n + 1);
	if (!buf) return -1;

	va_start(ap, fmt);
	int m = vsnprintf(buf, (size_t)n + 1, fmt, ap);
	va_end(ap);
	if (m < 0) {
		free(buf);
		return -1;
	}

	*out = buf;
	return m;
}

const char *maat_basename(const char *path) {
	const char *slash = strrchr(path, '/');
	return slash ? slash + 1 : path;
}

bool maat_parse_long(const char *s, long *out) {
	if (!s || !s[0]) return false;
	char *end = NULL;
	errno = 0;
	long n = strtol(s, &end, 10);
	if (errno != 0 || end == s || *end != '\0') return false;
	*out = n;
	return true;
}

const char *maat_ltoa(char *buf, size_t cap, long v) {
	snprintf(buf, cap, "%ld", v);
	return buf;
}

int maat_resolve_in_path(const char *bin, char *out, size_t cap) {
	if (strchr(bin, '/')) {
		if (access(bin, X_OK) != 0) return -1;
		if (snprintf(out, cap, "%s", bin) >= (int)cap) return -1;
		return 0;
	}

	const char *path = getenv("PATH");
	if (!path || !path[0]) return -1;

	char *dup = strdup(path);
	if (!dup) return -1;

	int rc = -1;
	for (char *save = NULL, *dir = strtok_r(dup, ":", &save); dir;
		 dir = strtok_r(NULL, ":", &save)) {
		char candidate[MAAT_PATH_MAX];
		if (snprintf(candidate, sizeof candidate, "%s/%s", dir, bin) >= (int)sizeof candidate) {
			continue;
		}
		if (access(candidate, X_OK) == 0) {
			if (snprintf(out, cap, "%s", candidate) < (int)cap) rc = 0;
			break;
		}
	}

	free(dup);
	return rc;
}

bool maat_in_path(const char *bin) {
	char buf[MAAT_PATH_MAX];
	return maat_resolve_in_path(bin, buf, sizeof buf) == 0;
}

int maat_run(const char *const argv[]) {
	pid_t pid = fork();
	if (pid < 0) return -1;
	if (pid == 0) {
		int dn = open("/dev/null", O_WRONLY | O_CLOEXEC);
		if (dn >= 0) {
			dup2(dn, STDOUT_FILENO);
			dup2(dn, STDERR_FILENO);
			if (dn > STDERR_FILENO) close(dn);
		}
		execvp(argv[0], (char *const *)argv);
		_exit(127);
	}

	int status;
	while (waitpid(pid, &status, 0) < 0) {
		if (errno != EINTR) return -1;
	}
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

int maat_run_capture(const char *const argv[], char **out) {
	*out = NULL;
	int pipefd[2];
	if (pipe(pipefd) != 0) return -1;

	pid_t pid = fork();
	if (pid < 0) {
		close(pipefd[0]);
		close(pipefd[1]);
		return -1;
	}
	if (pid == 0) {
		close(pipefd[0]);
		dup2(pipefd[1], STDOUT_FILENO);
		int dn = open("/dev/null", O_WRONLY | O_CLOEXEC);
		if (dn >= 0) {
			dup2(dn, STDERR_FILENO);
			if (dn > STDERR_FILENO) close(dn);
		}
		if (pipefd[1] > STDOUT_FILENO) close(pipefd[1]);
		execvp(argv[0], (char *const *)argv);
		_exit(127);
	}

	close(pipefd[1]);
	struct maat_buf buf = {0};
	for (;;) {
		char chunk[4096];
		ssize_t r = read(pipefd[0], chunk, sizeof chunk);
		if (r == 0) break;
		if (r < 0) {
			if (errno == EINTR) continue;
			break;
		}
		maat_buf_putn(&buf, chunk, (size_t)r);
	}
	close(pipefd[0]);

	int status;
	while (waitpid(pid, &status, 0) < 0) {
		if (errno != EINTR) {
			maat_buf_free(&buf);
			return -1;
		}
	}

	maat_buf_putc(&buf, '\0');
	*out = buf.data;
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

int maat_read_file(const char *path, size_t max_bytes, char **out, size_t *out_len) {
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0) return -1;

	struct maat_buf b = {0};
	char chunk[MAAT_READ_CHUNK];
	int rc = -1;

	struct stat st;
	if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0) {
		size_t hint = (size_t)st.st_size + 1;
		if (max_bytes && hint > max_bytes + 1) hint = max_bytes + 1;
		maat_buf_grow(&b, hint);
	}

	for (;;) {
		ssize_t n = read(fd, chunk, sizeof chunk);
		if (n < 0) {
			if (errno == EINTR) continue;
			goto done;
		}
		if (n == 0) break;
		if (max_bytes && b.len + (size_t)n > max_bytes) goto done;
		if (maat_buf_putn(&b, chunk, (size_t)n) != 0) goto done;
	}

	if (maat_buf_putc(&b, '\0') != 0) goto done;
	b.len--;
	*out = b.data;
	if (out_len) *out_len = b.len;
	b.data = NULL;
	rc = 0;

done:
	close(fd);
	maat_buf_free(&b);
	return rc;
}

void maat_install_signal_handler(int sig, void (*handler)(int)) {
	struct sigaction sa = {0};
	sa.sa_handler = handler;
	sigemptyset(&sa.sa_mask);
	sigaction(sig, &sa, NULL);
}

void maat_ignore_signal(int sig) {
	struct sigaction sa = {0};
	sa.sa_handler = SIG_IGN;
	sigemptyset(&sa.sa_mask);
	sigaction(sig, &sa, NULL);
}

int maat_buf_grow(struct maat_buf *b, size_t need) {
	if (b->len + need <= b->cap) return 0;
	size_t cap = b->cap ? b->cap : MAAT_BUF_MIN_CAP;
	while (cap < b->len + need)
		cap *= 2;
	char *data = realloc(b->data, cap);
	if (!data) return -1;
	b->data = data;
	b->cap = cap;
	return 0;
}

int maat_buf_putn(struct maat_buf *b, const void *s, size_t n) {
	if (maat_buf_grow(b, n) != 0) return -1;
	memcpy(b->data + b->len, s, n);
	b->len += n;
	return 0;
}

int maat_buf_puts(struct maat_buf *b, const char *s) {
	return maat_buf_putn(b, s, strlen(s));
}

int maat_buf_putc(struct maat_buf *b, char c) {
	return maat_buf_putn(b, &c, 1);
}

int maat_buf_printf(struct maat_buf *b, const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (n < 0) return -1;
	if (maat_buf_grow(b, (size_t)n + 1) != 0) return -1;
	va_start(ap, fmt);
	int m = vsnprintf(b->data + b->len, (size_t)n + 1, fmt, ap);
	va_end(ap);
	if (m < 0) return -1;
	b->len += (size_t)m;
	return m;
}

void maat_buf_free(struct maat_buf *b) {
	free(b->data);
	b->data = NULL;
	b->len = 0;
	b->cap = 0;
}
