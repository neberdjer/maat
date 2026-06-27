// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

#ifndef MAAT_CONST_H
#define MAAT_CONST_H

#ifndef MAAT_VERSION
#define MAAT_VERSION "0.1.0"
#endif

#define MAAT_PATH_MAX 4096
#define MAAT_DIR_MODE 0755
#define MAAT_DATA_SUBDIR "data"
#define MAAT_PUBLIC_SUBDIR "public"
#define MAAT_WORK_SUBDIR "work"
#define MAAT_OUTPUT_SUBDIR "output"
#define MAAT_CUTS_SUBDIR "cuts"
#define MAAT_FEEDS_SUBDIR "feeds"
#define MAAT_INDEX_FILE "views/index.html"
#define MAAT_ENV_FILE_DEFAULT ".env"

#define MAAT_READ_CHUNK (64u * 1024)
#define MAAT_BUF_MIN_CAP 256u
#define MAAT_INT_STR_CAP 32
#define MAAT_LISTEN_ADDR_CAP 256
#define MAAT_REQ_BODY_CAP (MAAT_PATH_MAX + 64)
#define MAAT_TOKEN_CAP 128

#define MAAT_DEFAULT_BIND "127.0.0.1"
#define MAAT_DEFAULT_PORT 8080
#define MAAT_PORT_MAX 65535
#define MAAT_HTTP_THREADS 16
#define MAAT_DB_POOL_SIZE 8
#define MAAT_DB_POOL_MAX 1024
#define MAAT_WORKERS 4
#define MAAT_TRANSCRIBE_WORKERS 1
#define MAAT_CUT_WORKERS 1
#define MAAT_NET_WORKERS 2
#define MAAT_SCAN_INTERVAL_S 300
#define MAAT_SCAN_MAX_DEPTH 64

#define MAAT_WHISPER_BIN "whisper-cli"
#define MAAT_FFMPEG_BIN "ffmpeg"
#define MAAT_FFPROBE_BIN "ffprobe"
#define MAAT_WHISPER_SAMPLE_RATE "16000"
#define MAAT_CUT_METHOD "copy"
#define MAAT_DEFAULT_AUDIO_EXT "mp3"
#define MAAT_AD_CHAPTER_TITLE "Advertisement"

#define MAAT_HTTP_TIMEOUT_S 300
#define MAAT_HTTP_CONNECT_TIMEOUT_S 10
#define MAAT_YXML_STACK 4096
#define MAAT_ANTHROPIC_URL "https://api.anthropic.com"
#define MAAT_ANTHROPIC_VERSION "2023-06-01"
#define MAAT_LLM_MAX_TOKENS 8192

#define MAAT_AUDIO_EXTS \
	{".mp3", ".m4a", ".m4b", ".aac", ".ogg", ".opus", ".flac", ".wav", NULL}

#endif
