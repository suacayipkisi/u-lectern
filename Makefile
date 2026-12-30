VERSION := 0.1.0
# Linux, and Windows in MSYS2's UCRT64 (there libvterm and ConPTY stand in for VTE: src/platform/).
ifneq ($(filter Windows_NT,$(OS)),)
WIN32 := 1
EXE   := .exe
PKGS  := gtk4 gtksourceview-5 json-glib-1.0 md4c vterm libcrypto
WIN32_CFLAGS := -include platform/win32.h -D_GNU_SOURCE -D__USE_MINGW_ANSI_STDIO=1
WIN32_LIBS   := -lws2_32 -lshlwapi -lbcrypt -liphlpapi -ldwmapi -lcomctl32 -lgdi32 -mwindows
else
PKGS  := gtk4 gtksourceview-5 json-glib-1.0 vte-2.91-gtk4 gio-unix-2.0 md4c libcrypto
endif

CFLAGS ?= -O2 -g
CFLAGS += -Wall -Wextra -std=c23
PREFIX ?= /usr/local
ID := io.github.suacayipkisi.ulaude

APP_SRC := $(wildcard src/*.c src/preview/*.c src/ui/*.c src/session/*.c src/access/*.c)
ifdef WIN32
APP_SRC += $(wildcard src/platform/*.c)
endif
APP_HDR := $(wildcard src/*.h src/*/*.h)
APP_OBJ := $(APP_SRC:src/%.c=build/obj/%.o) build/obj/resources.o
APP_CFLAGS := $(shell pkg-config --cflags $(PKGS)) -Isrc -DULAUDE_VERSION='"$(VERSION)"' $(WIN32_CFLAGS)

ICONS := $(wildcard data/icons/*.svg)
TESTS := $(patsubst tests/test_%.c,build/test-%,$(wildcard tests/test_*.c))

all: build/ulaude$(EXE) build/ulaude-hook$(EXE) build/compile_commands.json

build/ulaude$(EXE): $(APP_OBJ)
	$(CC) $(CFLAGS) -o $@ $(APP_OBJ) $(LDFLAGS) $(shell pkg-config --libs $(PKGS)) -lm $(WIN32_LIBS)

build/obj/%.o: src/%.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(APP_CFLAGS) -MMD -MP -c $< -o $@

# The program the hooks run: no library at all, so it starts in a millisecond.
build/ulaude-hook$(EXE): src/hook/hook.c | build
	$(CC) $(CFLAGS) -o $@ $< $(if $(WIN32),-lws2_32)

build/resources.xml: $(ICONS) Makefile | build
	@( echo '<?xml version="1.0" encoding="UTF-8"?><gresources>'; \
	   echo '<gresource prefix="/io/github/suacayipkisi/ulaude/icons">'; \
	   for f in $(ICONS); do \
	     echo "<file alias=\"scalable/actions/ulaude-$$(basename $$f .svg)-symbolic.svg\">$$f</file>"; done; \
	   echo '</gresource><gresource prefix="/io/github/suacayipkisi/ulaude">'; \
	   echo '<file alias="dark-classic.xml">styles/dark-classic.xml</file>'; \
	   echo '<file alias="InterVariable.ttf">data/InterVariable.ttf</file>'; \
	   echo '</gresource></gresources>' ) > $@
build/resources.c: build/resources.xml $(ICONS) styles/dark-classic.xml data/InterVariable.ttf
	glib-compile-resources --sourcedir=. --generate-source --target=$@ $<
build/obj/resources.o: build/resources.c
	@mkdir -p $(@D)
	$(CC) -O0 -w $(shell pkg-config --cflags gio-2.0) -c $< -o $@

build:
	@mkdir -p build

build/compile_commands.json: Makefile $(APP_SRC) | build
	@( echo '['; sep=; for f in $(APP_SRC); do \
	     printf '%s{"directory":"%s","file":"%s","command":"%s"}' "$$sep" "$(CURDIR)" "$$f" \
	       '$(CC) $(subst ",\",$(CFLAGS) $(APP_CFLAGS)) -c '"$$f"; sep=,; done; echo ']' ) > $@

# Tests name the sources they need in a "// sources:" line.
build/test-%: tests/test_%.c build/ulaude-hook$(EXE) $(APP_SRC) $(APP_HDR) | build
	$(CC) $(CFLAGS) $(APP_CFLAGS) $(TEST_CFLAGS) -o $@ $< $$(sed -n 's,^// sources: ,,p' $<) $(shell pkg-config --libs $(PKGS)) -lm

test: $(TESTS)
	@fail=0; for t in $(TESTS); do $$t || fail=1; done; exit $$fail

test-asan:
	$(MAKE) clean-tests
	$(MAKE) test TEST_CFLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer'
	$(MAKE) clean-tests

clean-tests:
	rm -f $(TESTS)

install: all
	install -Dm755 build/ulaude $(DESTDIR)$(PREFIX)/bin/ulaude
	install -Dm755 build/ulaude-hook $(DESTDIR)$(PREFIX)/libexec/ulaude/ulaude-hook
	install -Dm644 data/$(ID).desktop $(DESTDIR)$(PREFIX)/share/applications/$(ID).desktop
	install -Dm644 data/$(ID).svg $(DESTDIR)$(PREFIX)/share/icons/hicolor/scalable/apps/$(ID).svg

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/ulaude $(DESTDIR)$(PREFIX)/libexec/ulaude/ulaude-hook
	rm -f $(DESTDIR)$(PREFIX)/share/applications/$(ID).desktop
	rm -f $(DESTDIR)$(PREFIX)/share/icons/hicolor/scalable/apps/$(ID).svg

format:
	clang-format -i $$(find src tests -name '*.[ch]' ! -name emoji_bin.h ! -name entities.h)

clean:
	rm -rf build


.PHONY: all install uninstall test test-asan clean-tests format clean
-include $(APP_OBJ:.o=.d)
