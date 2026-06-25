// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#define _XOPEN_SOURCE 700

#include "dotenv.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *trim(char *s) {
	while (*s && isspace((unsigned char)*s))
		s++;
	char *end = s + strlen(s);
	while (end > s && isspace((unsigned char)end[-1]))
		end--;
	*end = '\0';
	return s;
}

void dotenv_load(const char *path) {
	FILE *f = fopen(path, "r");
	if (!f) return;

	char *line = NULL;
	size_t cap = 0;
	while (getline(&line, &cap, f) != -1) {
		char *key = trim(line);
		if (*key == '#' || *key == '\0') continue;
		if (strncmp(key, "export ", sizeof("export ") - 1) == 0) {
			key = trim(key + sizeof("export ") - 1);
		}

		char *eq = strchr(key, '=');
		if (!eq) continue;
		*eq = '\0';
		key = trim(key);
		char *val = trim(eq + 1);
		if (!*key) continue;

		size_t vlen = strlen(val);
		if (vlen >= 2 && (val[0] == '"' || val[0] == '\'') && val[vlen - 1] == val[0]) {
			val[vlen - 1] = '\0';
			val++;
		}

		setenv(key, val, 0);
	}

	free(line);
	fclose(f);
}
