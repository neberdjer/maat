// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#define _XOPEN_SOURCE 700

#include "paths.h"

#include "const.h"

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int exe_dir(char *out, size_t cap) {
	char exe[MAAT_PATH_MAX];
	ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
	if (n <= 0) return -1;
	exe[n] = '\0';
	char *slash = strrchr(exe, '/');
	if (!slash) return -1;
	*slash = '\0';
	if (snprintf(out, cap, "%s", exe) >= (int)cap) return -1;
	return 0;
}

const char *paths_data_dir(void) {
	const char *env = getenv("MAAT_DATA_DIR");
	if (env && env[0]) return env;

	static char cached[MAAT_PATH_MAX];
	if (cached[0]) return cached;

	char dir[MAAT_PATH_MAX];
	if (exe_dir(dir, sizeof dir) == 0 &&
		snprintf(cached, sizeof cached, "%s/%s", dir, MAAT_DATA_SUBDIR) < (int)sizeof cached) {
		return cached;
	}

	snprintf(cached, sizeof cached, "./%s", MAAT_DATA_SUBDIR);
	return cached;
}

const char *paths_public_dir(void) {
	const char *env = getenv("MAAT_PUBLIC_DIR");
	if (env && env[0]) return env;

	static char cached[MAAT_PATH_MAX];
	if (cached[0]) return cached;

	char dir[MAAT_PATH_MAX];
	if (exe_dir(dir, sizeof dir) == 0) {
		if (snprintf(cached, sizeof cached, "%s/%s", dir, MAAT_PUBLIC_SUBDIR) < (int)sizeof cached &&
			access(cached, F_OK) == 0) {
			return cached;
		}
		if (snprintf(cached, sizeof cached, "%s/../share/maat/%s", dir, MAAT_PUBLIC_SUBDIR) < (int)sizeof cached &&
			access(cached, F_OK) == 0) {
			return cached;
		}
	}

	snprintf(cached, sizeof cached, "./%s", MAAT_PUBLIC_SUBDIR);
	return cached;
}

int paths_mkdir_p(const char *path) {
	char *tmp = strdup(path);
	if (!tmp) return -1;

	size_t len = strlen(tmp);
	if (len > 1 && tmp[len - 1] == '/') tmp[len - 1] = '\0';

	int rc = 0;
	for (char *p = tmp + 1; *p; p++) {
		if (*p != '/') continue;
		*p = '\0';
		if (mkdir(tmp, MAAT_DIR_MODE) != 0 && errno != EEXIST) {
			rc = -1;
			goto done;
		}
		*p = '/';
	}
	if (mkdir(tmp, MAAT_DIR_MODE) != 0 && errno != EEXIST) rc = -1;

done:;
	int saved = errno;
	free(tmp);
	errno = saved;
	return rc;
}

int paths_join(char *out, size_t cap, const char *a, const char *b) {
	size_t la = strlen(a);
	bool slash = la > 0 && a[la - 1] == '/';
	int n = snprintf(out, cap, "%s%s%s", a, slash ? "" : "/", b);
	if (n < 0 || (size_t)n >= cap) return -1;
	return 0;
}
