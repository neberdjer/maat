.DEFAULT_GOAL := all

MAKEFLAGS += -j$(shell nproc 2>/dev/null || echo 4)

VERSION    := 0.1.0
NAME       := maat

BUILDDIR   := build
PREFIX     ?= /usr/local
DESTDIR    ?=
CC         ?= cc
PKG_CONFIG ?= pkg-config

WARN := \
	-Wall -Wextra -Wpedantic -Wshadow \
	-Wstrict-prototypes -Wmissing-prototypes \
	-Wvla -Wformat=2 -Wformat-security \
	-Wnull-dereference -Wpointer-arith

HARDEN := \
	-fstack-protector-strong -fno-plt -fno-common -D_FORTIFY_SOURCE=2

PKGS_CORE  := libcurl json-c libpq libmagic
PKG_CFLAGS := $(shell $(PKG_CONFIG) --cflags $(PKGS_CORE))
PKG_LIBS   := $(shell $(PKG_CONFIG) --libs   $(PKGS_CORE))

CFLAGS  ?= -O2 -g
CFLAGS  := $(CFLAGS) -std=c17 $(WARN) $(HARDEN) \
           -D_XOPEN_SOURCE=700 \
           -DMAAT_VERSION=\"$(VERSION)\" \
           -Isrc -MMD -MP \
           $(PKG_CFLAGS) -pthread
LDFLAGS ?=
LDLIBS  := $(LDLIBS) $(PKG_LIBS) -pthread -lm

VENDOR_WARN_FILTER := -Wpedantic -Wmissing-prototypes -Wstrict-prototypes -Wshadow -Wnull-dereference

MAAT_SRCS := \
	src/main.c \
	src/core/log.c \
	src/core/util.c \
	src/core/paths.c \
	src/config/config.c \
	src/config/dotenv.c \
	src/config/settings.c \
	src/db/db.c \
	src/db/migrate.c \
	src/db/episodes.c \
	src/db/watch_dirs.c \
	src/db/feeds.c \
	src/db/transcripts.c \
	src/db/segments.c \
	src/db/llm_profiles.c \
	src/hash/hash.c \
	src/net/http.c \
	src/llm/provider.c \
	src/llm/anthropic.c \
	src/llm/openai.c \
	src/llm/prompt.c \
	src/llm/detect.c \
	src/watch/scan.c \
	src/transcribe/whisper.c \
	src/audio/cut.c \
	src/audio/probe.c \
	src/core/json.c \
	src/pipeline/pool.c \
	src/pipeline/scheduler.c \
	src/rss/parse.c \
	src/rss/feed.c \
	src/rss/generate.c \
	src/api/api.c \
	src/api/auth.c \
	src/api/respond.c \
	src/api/health.c \
	src/api/episodes.c \
	src/api/watch_dirs.c \
	src/api/feeds.c \
	src/http/server.c

MAAT_VENDOR_SRCS := \
	src/vendor/sha256/sha256.c \
	src/vendor/yxml/yxml.c \
	src/vendor/civetweb/civetweb.c

CIVET_CFLAGS := -std=c17 -w -pthread -DNO_SSL -DNO_CGI -DUSE_STACK_SIZE=102400

MIGRATIONS_DIR  := migrations
MIGRATION_FILES := $(sort $(wildcard $(MIGRATIONS_DIR)/*.sql))
GEN_TOOL        := $(BUILDDIR)/tools/gen_migrations
GEN_MIGRATIONS  := $(BUILDDIR)/gen/migrations.c

MAAT_OBJS := $(MAAT_SRCS:%.c=$(BUILDDIR)/%.o) \
             $(MAAT_VENDOR_SRCS:%.c=$(BUILDDIR)/%.o) \
             $(BUILDDIR)/gen/migrations.o
MAAT_BIN  := $(BUILDDIR)/$(NAME)

CHECK_SRCS := tools/check_headers.c
CHECK_OBJS := $(CHECK_SRCS:%.c=$(BUILDDIR)/%.o)
CHECK_BIN  := $(BUILDDIR)/check_headers

OBJS := $(MAAT_OBJS) $(CHECK_OBJS)
DEPS := $(OBJS:.o=.d)

.PHONY: all
all: $(MAAT_BIN)

$(MAAT_BIN): $(MAAT_OBJS)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(CHECK_BIN): $(CHECK_OBJS)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

$(BUILDDIR)/src/vendor/civetweb/civetweb.o: src/vendor/civetweb/civetweb.c
	@mkdir -p $(@D)
	$(CC) $(CIVET_CFLAGS) -O2 -c -o $@ $<

$(BUILDDIR)/src/vendor/%.o: src/vendor/%.c
	@mkdir -p $(@D)
	$(CC) $(filter-out $(VENDOR_WARN_FILTER),$(CFLAGS)) -Wno-unused-parameter -Isrc/vendor/yxml -c -o $@ $<

$(BUILDDIR)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c -o $@ $<

$(GEN_TOOL): tools/gen_migrations.c
	@mkdir -p $(@D)
	$(CC) -std=c17 -O2 $(WARN) -o $@ $<

$(GEN_MIGRATIONS): $(MIGRATION_FILES) $(GEN_TOOL)
	@mkdir -p $(@D)
	$(GEN_TOOL) $(MIGRATIONS_DIR) > $@

$(BUILDDIR)/gen/migrations.o: $(GEN_MIGRATIONS)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c -o $@ $<

.PHONY: test
test: $(CHECK_BIN)
	$(CHECK_BIN) --check src
	$(CHECK_BIN) --check tools

.PHONY: apply-headers
apply-headers: $(CHECK_BIN)
	$(CHECK_BIN) --apply src
	$(CHECK_BIN) --apply tools

FMT_SRCS := $(shell find src -path src/vendor -prune -o \( -name '*.c' -o -name '*.h' \) -print) $(wildcard tools/*.c)

.PHONY: fmt
fmt:
	clang-format -i $(FMT_SRCS)

.PHONY: fmt-check
fmt-check:
	clang-format --dry-run -Werror $(FMT_SRCS)

SAN_BUILDDIR := build-san
SAN_OBJS     := $(MAAT_SRCS:%.c=$(SAN_BUILDDIR)/%.o)
SAN_VOBJS    := $(MAAT_VENDOR_SRCS:%.c=$(SAN_BUILDDIR)/%.o)
SAN_DEPS     := $(SAN_OBJS:.o=.d)
SAN_BIN      := $(SAN_BUILDDIR)/$(NAME)
SAN_FLAGS    := -O0 -g3 -fsanitize=address,undefined -fno-omit-frame-pointer
SAN_CFLAGS   := $(filter-out -D_FORTIFY_SOURCE=2,$(CFLAGS))

$(SAN_BIN): $(SAN_OBJS) $(SAN_VOBJS) $(SAN_BUILDDIR)/gen/migrations.o
	@mkdir -p $(@D)
	$(CC) $(SAN_CFLAGS) $(SAN_FLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(SAN_BUILDDIR)/src/vendor/civetweb/civetweb.o: src/vendor/civetweb/civetweb.c
	@mkdir -p $(@D)
	$(CC) $(CIVET_CFLAGS) -O0 -g3 $(SAN_FLAGS) -c -o $@ $<

$(SAN_BUILDDIR)/src/vendor/%.o: src/vendor/%.c
	@mkdir -p $(@D)
	$(CC) $(filter-out $(VENDOR_WARN_FILTER),$(SAN_CFLAGS)) -Wno-unused-parameter -Isrc/vendor/yxml $(SAN_FLAGS) -c -o $@ $<

$(SAN_BUILDDIR)/src/%.o: src/%.c
	@mkdir -p $(@D)
	$(CC) $(SAN_CFLAGS) $(SAN_FLAGS) -c -o $@ $<

$(SAN_BUILDDIR)/gen/migrations.o: $(GEN_MIGRATIONS)
	@mkdir -p $(@D)
	$(CC) $(SAN_CFLAGS) $(SAN_FLAGS) -c -o $@ $<

.PHONY: sanitize
sanitize: $(SAN_BIN)

-include $(SAN_DEPS)

.PHONY: install
install: $(MAAT_BIN)
	install -Dm755 $(MAAT_BIN) $(DESTDIR)$(PREFIX)/bin/$(NAME)
	install -dm755 $(DESTDIR)$(PREFIX)/share/$(NAME)/public
	cp -r public/. $(DESTDIR)$(PREFIX)/share/$(NAME)/public/

.PHONY: clean
clean:
	rm -rf $(BUILDDIR) $(SAN_BUILDDIR)

-include $(DEPS)
