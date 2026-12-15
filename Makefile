CC ?= cc
AR ?= ar
CFLAGS ?= -O2
WARN = -std=c99 -Wall -Wextra -Wpedantic -Werror
INCLUDES = -Icore/include -Icore/src
BUILD ?= build
MODULES = json responses cart
OBJECTS = $(MODULES:%=$(BUILD)/%.o)
LIB = $(BUILD)/libchalos.a
TESTS = $(MODULES:%=$(BUILD)/test-%)

.PHONY: all test test-c demo sanitize
all: $(LIB)

$(BUILD):
	mkdir -p $@

$(BUILD)/%.o: core/src/%.c core/include/chalos.h core/src/json.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(INCLUDES) $(CFLAGS) $(WARN) -c $< -o $@

$(LIB): $(OBJECTS)
	$(AR) rcs $@ $^

$(BUILD)/test-%: core/tests/%.c $(LIB)
	$(CC) $(CPPFLAGS) $(INCLUDES) $(CFLAGS) $(WARN) $< $(LIB) $(LDFLAGS) -o $@

$(BUILD)/offline: core/examples/offline.c $(LIB)
	$(CC) $(CPPFLAGS) $(INCLUDES) $(CFLAGS) $(WARN) $< $(LIB) $(LDFLAGS) -o $@

demo: $(BUILD)/offline
	$< downtown
	$< taraval

test-c: $(TESTS)
	@set -e; for test in $(TESTS); do echo "$$test"; "$$test"; done

test: test-c $(BUILD)/offline
	python3 -B core/tests/parity.py $(BUILD)/offline

sanitize:
	$(MAKE) BUILD=build/sanitize CFLAGS="-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all" test

.PHONY: 3ds 3ds-docker
3ds:
	$(MAKE) -f ports/3ds/native.mk

3ds-docker:
	docker run --rm --network none -v "$(CURDIR):/project" -w /project devkitpro/devkitarm@sha256:116afba8df8453961de2936ffab20dd441edf4d682856c1ec8b0e53d7ed0bbf5 make 3ds
	python3 ports/3ds/package.py

PORT = ports/3ds
PORT_SRC = $(PORT)/network.c $(PORT)/test.c $(PORT)/app.c $(PORT)/qr.c $(PORT)/vendor/qrcodegen.c
$(BUILD)/test-3ds: $(PORT_SRC) $(PORT)/network.h $(PORT)/app.h $(PORT)/qr.h $(PORT)/vendor/qrcodegen.h $(LIB)
	$(CC) $(CPPFLAGS) $(INCLUDES) -I$(PORT)/vendor $(CFLAGS) $(WARN) $(PORT_SRC) $(LIB) $(LDFLAGS) -o $@

.PHONY: test-3ds
test-3ds: $(BUILD)/test-3ds
	$< > $(BUILD)/qr.gray

test: test-3ds

.PHONY: 3ds-zip
3ds-zip: 3ds
	python3 ports/3ds/package.py

$(BUILD)/check-live: $(PORT)/check.c $(PORT)/network.c $(PORT)/https.c $(PORT)/network.h $(LIB)
	$(CC) $(CPPFLAGS) $(INCLUDES) $(CFLAGS) $(WARN) $(filter %.c,$^) $(LIB) -lcurl -o $@

UI_SRC = $(PORT)/test_ui.c $(PORT)/ui.c $(PORT)/app.c $(PORT)/qr.c $(PORT)/vendor/qrcodegen.c
$(BUILD)/test-ui: $(UI_SRC) $(PORT)/feedback.h $(PORT)/music.h $(PORT)/effects.def $(PORT)/photos.def $(PORT)/app.h $(PORT)/ui.h $(PORT)/qr.h $(PORT)/art/ui.bin $(LIB)
	$(CC) $(CPPFLAGS) $(INCLUDES) -I$(PORT)/vendor $(CFLAGS) $(WARN) $(UI_SRC) $(LIB) $(LDFLAGS) -o $@

test-3ds: test-ui
.PHONY: test-ui
test-ui: $(BUILD)/test-ui
	$< > $(BUILD)/screens.rgb
