.PHONY: all cli test clean

CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2
CPPFLAGS ?= -Iinclude -DOLVI_FMT_PCX -DOLVI_EXPORTER_PNG
LDFLAGS ?=

BUILD_DIR := build
SRC_CORE := $(wildcard src/core/*.c)
SRC_PNG := src/exporters/png/png_export.c
SRC_PCX := formats/pcx/pcx.c
SRC_CLI := apps/cli/main.c
SRC_TEST := tests/test_main.c

OBJ_CORE := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_CORE))
OBJ_PNG := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_PNG))
OBJ_PCX := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_PCX))
OBJ_CLI := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_CLI))
OBJ_TEST := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_TEST))

all: cli

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

cli: $(BUILD_DIR)/olvi$(EXE)
$(BUILD_DIR)/olvi$(EXE): $(OBJ_CORE) $(OBJ_PNG) $(OBJ_PCX) $(OBJ_CLI)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

test: $(BUILD_DIR)/olvi_tests$(EXE)
	$(BUILD_DIR)/olvi_tests$(EXE)

$(BUILD_DIR)/olvi_tests$(EXE): $(OBJ_CORE) $(OBJ_PNG) $(OBJ_PCX) $(OBJ_TEST)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

clean:
	rm -rf $(BUILD_DIR)
