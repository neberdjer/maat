// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#include "provider.h"

#include "core/log.h"
#include "core/util.h"
#include "llm/backend.h"
#include "net/http.h"

#include <string.h>

char *provider_complete(const struct llm_profile *p, const char *system, const char *user,
						const char **err) {
	if (strcmp(p->provider, "anthropic") == 0) return anthropic_complete(p, system, user, err);
	if (strcmp(p->provider, "openai") == 0) return openai_complete(p, system, user, err);
	if (err) *err = "unknown provider";
	return NULL;
}

char *llm_request(const char *url, const char *const *headers, size_t nheaders, const char *body,
				  char *(*parse)(const char *resp), const char *tag, const char **err) {
	struct maat_buf resp = {0};
	long status = 0;
	int rc = http_post(url, headers, nheaders, body, &resp, &status);
	maat_buf_putc(&resp, '\0');

	char *out = NULL;
	if (rc != 0) {
		if (err) *err = "provider request failed";
	} else if (status != 200) {
		log_error("%s http %ld: %s", tag, status, resp.data ? resp.data : "");
		if (err) *err = "provider returned an error status";
	} else {
		out = parse(resp.data);
		if (!out && err) *err = "provider response had no content";
	}

	maat_buf_free(&resp);
	return out;
}
