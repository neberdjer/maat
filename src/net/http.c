// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "http.h"

#include "core/const.h"
#include "core/util.h"

#include <curl/curl.h>
#include <string.h>

static size_t write_cb(char *ptr, size_t size, size_t nmemb, void *ud) {
	size_t n = size * nmemb;
	if (maat_buf_putn(ud, ptr, n) != 0) return 0;
	return n;
}

int http_post(const char *url, const char *const *headers, size_t nheaders,
			  const char *body, struct maat_buf *resp, long *status) {
	CURL *c = curl_easy_init();
	if (!c) return -1;

	struct curl_slist *hl = NULL;
	for (size_t i = 0; i < nheaders; i++)
		hl = curl_slist_append(hl, headers[i]);

	curl_easy_setopt(c, CURLOPT_URL, url);
	curl_easy_setopt(c, CURLOPT_POST, 1L);
	curl_easy_setopt(c, CURLOPT_POSTFIELDS, body);
	curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)strlen(body));
	if (hl) curl_easy_setopt(c, CURLOPT_HTTPHEADER, hl);
	curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_cb);
	curl_easy_setopt(c, CURLOPT_WRITEDATA, resp);
	curl_easy_setopt(c, CURLOPT_TIMEOUT, (long)MAAT_HTTP_TIMEOUT_S);
	curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, (long)MAAT_HTTP_CONNECT_TIMEOUT_S);
	curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);

	CURLcode rc = curl_easy_perform(c);
	if (rc == CURLE_OK && status) curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, status);

	curl_slist_free_all(hl);
	curl_easy_cleanup(c);
	return rc == CURLE_OK ? 0 : -1;
}

int http_get(const char *url, struct maat_buf *resp, long *status) {
	CURL *c = curl_easy_init();
	if (!c) return -1;

	curl_easy_setopt(c, CURLOPT_URL, url);
	curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_cb);
	curl_easy_setopt(c, CURLOPT_WRITEDATA, resp);
	curl_easy_setopt(c, CURLOPT_TIMEOUT, (long)MAAT_HTTP_TIMEOUT_S);
	curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, (long)MAAT_HTTP_CONNECT_TIMEOUT_S);
	curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);

	CURLcode rc = curl_easy_perform(c);
	if (rc == CURLE_OK && status) curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, status);

	curl_easy_cleanup(c);
	return rc == CURLE_OK ? 0 : -1;
}
