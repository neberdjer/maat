// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#define _XOPEN_SOURCE 700

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int is_sql(const struct dirent *e) {
	size_t n = strlen(e->d_name);
	return n > 4 && strcmp(e->d_name + n - 4, ".sql") == 0;
}

static int parse_version(const char *name) {
	if (strspn(name, "0123456789") < 4 || name[4] != '_') return -1;
	return atoi(name);
}

static int emit_file(const char *dir, const char *name, int version) {
	char path[4096];
	if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) {
		fprintf(stderr, "gen_migrations: path too long: %s/%s\n", dir, name);
		return -1;
	}

	FILE *f = fopen(path, "rb");
	if (!f) {
		perror(path);
		return -1;
	}

	printf("\t{%d,\n\t \"", version);
	int c;
	while ((c = fgetc(f)) != EOF) {
		if (c == '\n') {
			fputs("\\n\"\n\t \"", stdout);
			continue;
		}
		if (c == '\\' || c == '"') putchar('\\');
		putchar(c);
	}
	fputs("\"\n\t},\n", stdout);

	fclose(f);
	return 0;
}

int main(int argc, char **argv) {
	if (argc != 2) {
		fprintf(stderr, "usage: %s <migrations-dir>\n", argv[0]);
		return 2;
	}
	const char *dir = argv[1];

	struct dirent **list = NULL;
	int n = scandir(dir, &list, is_sql, alphasort);
	if (n < 0) {
		perror(dir);
		return 1;
	}

	printf("// SPDX-License-Identifier: AGPL-3.0-or-later\n");
	printf("// Copyright (C) 2026 creations\n");
	printf("// generated from %s/ by tools/gen_migrations; do not edit.\n\n", dir);
	printf("#include \"db/migrations.h\"\n\n");
	printf("const struct migration MIGRATIONS[] = {\n");

	int rc = 0, prev = 0;
	for (int i = 0; i < n; i++) {
		const char *name = list[i]->d_name;
		if (rc == 0) {
			int version = parse_version(name);
			if (version < 0) {
				fprintf(stderr, "gen_migrations: migration must be named NNNN_*.sql: %s\n", name);
				rc = 1;
			} else if (version <= prev) {
				fprintf(stderr, "gen_migrations: migration versions must strictly increase: %s\n", name);
				rc = 1;
			} else if (emit_file(dir, name, version) != 0) {
				rc = 1;
			} else {
				prev = version;
			}
		}
		free(list[i]);
	}
	free(list);

	if (rc != 0) return 1;

	printf("};\n\n");
	printf("const int MIGRATIONS_COUNT = %d;\n", n);
	return 0;
}
