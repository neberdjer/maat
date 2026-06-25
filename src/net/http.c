// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "http.h"

#include "core/const.h"
#include "core/util.h"

#include <arpa/inet.h>
#include <curl/curl.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static bool addr_blocked(const struct sockaddr *sa) {
	if (sa->sa_family == AF_INET) {
		uint32_t a = ntohl(((const struct sockaddr_in *)sa)->sin_addr.s_addr);
		uint8_t o1 = a >> 24, o2 = (a >> 16) & 0xff;
		if (o1 == 0 || o1 == 10 || o1 == 127) return true;
		if (o1 == 169 && o2 == 254) return true;
		if (o1 == 172 && o2 >= 16 && o2 <= 31) return true;
		if (o1 == 192 && o2 == 168) return true;
		if (o1 == 100 && o2 >= 64 && o2 <= 127) return true;
		if (o1 >= 224) return true;
		return false;
	}
	if (sa->sa_family == AF_INET6) {
		const uint8_t *b = ((const struct sockaddr_in6 *)sa)->sin6_addr.s6_addr;
		static const uint8_t zero[15] = {0};
		if (memcmp(b, zero, 15) == 0 && (b[15] == 0 || b[15] == 1)) return true;
		if (b[0] == 0xfe && (b[1] & 0xc0) == 0x80) return true;
		if ((b[0] & 0xfe) == 0xfc) return true;
		if (b[0] == 0xff) return true;
		static const uint8_t v4map[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff};
		if (memcmp(b, v4map, 12) == 0) {
			struct sockaddr_in v4 = {.sin_family = AF_INET};
			memcpy(&v4.sin_addr.s_addr, b + 12, 4);
			return addr_blocked((const struct sockaddr *)&v4);
		}
		return false;
	}
	return true;
}

static curl_socket_t guard_socket(void *clientp, curlsocktype purpose, struct curl_sockaddr *addr) {
	(void)clientp;
	(void)purpose;
	if (addr_blocked(&addr->addr)) return CURL_SOCKET_BAD;
	return socket(addr->family, addr->socktype, addr->protocol);
}

static size_t write_cb(char *ptr, size_t size, size_t nmemb, void *ud) {
	size_t n = size * nmemb;
	if (maat_buf_putn(ud, ptr, n) != 0) return 0;
	return n;
}

static void http_setup(CURL *c, const char *url, bool allow_private) {
	curl_easy_setopt(c, CURLOPT_URL, url);
	curl_easy_setopt(c, CURLOPT_TIMEOUT, (long)MAAT_HTTP_TIMEOUT_S);
	curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, (long)MAAT_HTTP_CONNECT_TIMEOUT_S);
	curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
	if (!allow_private) curl_easy_setopt(c, CURLOPT_OPENSOCKETFUNCTION, guard_socket);
}

int http_post(const char *url, const char *const *headers, size_t nheaders,
			  const char *body, struct maat_buf *resp, long *status) {
	CURL *c = curl_easy_init();
	if (!c) return -1;

	struct curl_slist *hl = NULL;
	for (size_t i = 0; i < nheaders; i++)
		hl = curl_slist_append(hl, headers[i]);

	curl_easy_setopt(c, CURLOPT_POST, 1L);
	curl_easy_setopt(c, CURLOPT_POSTFIELDS, body);
	curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)strlen(body));
	if (hl) curl_easy_setopt(c, CURLOPT_HTTPHEADER, hl);
	curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_cb);
	curl_easy_setopt(c, CURLOPT_WRITEDATA, resp);
	http_setup(c, url, true);

	CURLcode rc = curl_easy_perform(c);
	if (rc == CURLE_OK && status) curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, status);

	curl_slist_free_all(hl);
	curl_easy_cleanup(c);
	return rc == CURLE_OK ? 0 : -1;
}

int http_get(const char *url, struct maat_buf *resp, long *status, bool allow_private) {
	CURL *c = curl_easy_init();
	if (!c) return -1;

	curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_cb);
	curl_easy_setopt(c, CURLOPT_WRITEDATA, resp);
	curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
	http_setup(c, url, allow_private);

	CURLcode rc = curl_easy_perform(c);
	if (rc == CURLE_OK && status) curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, status);

	curl_easy_cleanup(c);
	return rc == CURLE_OK ? 0 : -1;
}

int http_get_file(const char *url, const char *path, long *status, bool allow_private) {
	FILE *f = fopen(path, "wb");
	if (!f) return -1;

	CURL *c = curl_easy_init();
	if (!c) {
		fclose(f);
		unlink(path);
		return -1;
	}

	curl_easy_setopt(c, CURLOPT_WRITEDATA, f);
	curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
	http_setup(c, url, allow_private);

	CURLcode rc = curl_easy_perform(c);
	long code = 0;
	curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
	if (status) *status = code;

	curl_easy_cleanup(c);
	fclose(f);

	if (rc != CURLE_OK || (code && code >= 400)) {
		unlink(path);
		return -1;
	}
	return 0;
}
