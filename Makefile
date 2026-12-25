# MiniLang v3.6.3 - gcc, LTO complet, PGO

CC       = gcc
LTO      = -flto -flto-partition=one
CFLAGS   = -std=gnu99 -Wall -Wextra -O3 -march=native $(LTO) -fwrapv -Iinclude
LDFLAGS  = -O3 -march=native $(LTO) -fwrapv

TARGET   = minilang
BUILD    = build
SOURCES  = $(wildcard src/*.c)
HEADERS  = $(wildcard include/*.h)
OBJECTS  = $(SOURCES:src/%.c=$(BUILD)/%.o)

.PHONY: all pgo test memcheck clean

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

$(BUILD)/%.o: src/%.c $(HEADERS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $@

# 1. build instrumenté  2. exécution des tests  3. rebuild avec le profil
pgo:
	rm -rf $(BUILD) $(TARGET)
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -fprofile-generate=$(CURDIR)/$(BUILD)/prof $(SOURCES) -o $(TARGET)
	./run_tests.sh > /dev/null || true
	$(CC) $(CFLAGS) -fprofile-use=$(CURDIR)/$(BUILD)/prof $(SOURCES) -o $(TARGET)

test: $(TARGET)
	./run_tests.sh

# Valgrind sur tous les tests : échoue à la moindre erreur ou fuite
memcheck: $(BUILD)/$(TARGET)-vg
	./memcheck.sh $<

# sans -march=native : valgrind ne décode pas l'AVX-512
$(BUILD)/$(TARGET)-vg: $(SOURCES) $(HEADERS) | $(BUILD)
	$(CC) -std=gnu99 -O1 -g -gdwarf-4 -fwrapv -Iinclude $(SOURCES) -o $@

clean:
	rm -rf $(BUILD) $(TARGET)
