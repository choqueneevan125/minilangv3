# MiniLang v3.9.1 - gcc, LTO complet, PGO

CC       = gcc
LTO      = -flto -flto-partition=one
CFLAGS   = -std=gnu99 -Wall -Wextra -O3 -march=native $(LTO) -fwrapv -Iinclude
LDFLAGS  = -O3 -march=native $(LTO) -fwrapv -rdynamic
LDLIBS   = -ldl
PREFIX  ?= $(HOME)/.local
MODULES  = $(patsubst examples/libs/%.c,$(BUILD)/modules/%.so,$(wildcard examples/libs/*.c))

TARGET   = minilang
BUILD    = build
SOURCES  = $(wildcard src/*.c)
HEADERS  = $(wildcard include/*.h)
OBJECTS  = $(SOURCES:src/%.c=$(BUILD)/%.o)

.PHONY: all pgo test memcheck modules window run-window install uninstall clean

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@ $(LDLIBS)

$(BUILD)/%.o: src/%.c $(HEADERS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $@

# 1. build instrumenté  2. exécution des tests  3. rebuild avec le profil
pgo:
	rm -rf $(BUILD) $(TARGET)
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -fprofile-generate=$(CURDIR)/$(BUILD)/prof $(SOURCES) -o $(TARGET) -rdynamic $(LDLIBS)
	$(MAKE) modules
	./run_tests.sh > /dev/null || true
	$(CC) $(CFLAGS) -fprofile-use=$(CURDIR)/$(BUILD)/prof $(SOURCES) -o $(TARGET) -rdynamic $(LDLIBS)

modules: $(MODULES)

$(BUILD)/modules/%.so: examples/libs/%.c include/minilang_api.h
	@mkdir -p $(BUILD)/modules
	CC="$(CC)" ./tools/minilang-build $< -o $@ -lm

# nécessite libsdl2-dev
window: $(BUILD)/sdl2/window.so

$(BUILD)/sdl2/window.so: examples/sdl2/window.c include/minilang_api.h
	@mkdir -p $(BUILD)/sdl2
	CC="$(CC)" ./tools/minilang-build $< -o $@ $$(pkg-config --cflags --libs sdl2 2>/dev/null || sdl2-config --cflags --libs)

run-window: $(TARGET) window
	MINILANG_PATH=$(BUILD)/sdl2 ./$(TARGET) examples/sdl2/main.ml

test: $(TARGET) modules
	./run_tests.sh

# Valgrind sur tous les tests : échoue à la moindre erreur ou fuite
memcheck: $(BUILD)/$(TARGET)-vg modules
	./memcheck.sh $<

# sans -march=native : valgrind ne décode pas l'AVX-512
$(BUILD)/$(TARGET)-vg: $(SOURCES) $(HEADERS) | $(BUILD)
	$(CC) -std=gnu99 -O1 -g -gdwarf-4 -fwrapv -Iinclude -rdynamic $(SOURCES) -o $@ $(LDLIBS)

install: $(TARGET)
	install -d $(PREFIX)/bin $(PREFIX)/include $(PREFIX)/lib/minilang $(PREFIX)/share/doc/minilang
	install -m 755 $(TARGET) tools/minilang-build $(PREFIX)/bin/
	install -m 644 include/minilang_api.h $(PREFIX)/include/
	install -m 644 lib/math.ml lib/string.ml lib/array.ml $(PREFIX)/lib/minilang/
	install -m 644 docs/LIBRARIES.md $(PREFIX)/share/doc/minilang/

uninstall:
	rm -f $(PREFIX)/bin/minilang $(PREFIX)/bin/minilang-build $(PREFIX)/include/minilang_api.h
	rm -f $(addprefix $(PREFIX)/lib/minilang/,math.ml string.ml array.ml)
	rm -rf $(PREFIX)/share/doc/minilang

clean:
	rm -rf $(BUILD) $(TARGET)
