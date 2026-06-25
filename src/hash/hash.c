// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "hash.h"

#include "core/const.h"
#include "vendor/sha256/sha256.h"

#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

int hash_file_sha256(const char *path, char *out) {
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0) return -1;

	struct sha256_ctx ctx;
	sha256_init(&ctx);

	uint8_t buf[MAAT_READ_CHUNK];
	int rc = -1;
	for (;;) {
		ssize_t n = read(fd, buf, sizeof buf);
		if (n < 0) {
			if (errno == EINTR) continue;
			goto done;
		}
		if (n == 0) break;
		sha256_update(&ctx, buf, (size_t)n);
	}

	uint8_t digest[SHA256_DIGEST_SIZE];
	sha256_final(&ctx, digest);
	sha256_to_hex(digest, out);
	rc = 0;

done:
	close(fd);
	return rc;
}

void hash_sha256_hex(const void *data, size_t len, char *out) {
	struct sha256_ctx ctx;
	sha256_init(&ctx);
	sha256_update(&ctx, data, len);

	uint8_t digest[SHA256_DIGEST_SIZE];
	sha256_final(&ctx, digest);
	sha256_to_hex(digest, out);
}
