// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_MIGRATIONS_H
#define MAAT_MIGRATIONS_H

struct migration {
	int version;
	const char *sql;
};

extern const struct migration MIGRATIONS[];
extern const int MIGRATIONS_COUNT;

#endif
