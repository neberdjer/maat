// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_AUDIO_PROBE_H
#define MAAT_AUDIO_PROBE_H

#include <stdbool.h>

bool probe_is_audio(const char *path);
double probe_duration(const char *ffprobe, const char *path);
long probe_bitrate(const char *ffprobe, const char *path);

#endif
