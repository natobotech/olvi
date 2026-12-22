.PHONY: all cli service test clean

CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2
CPPFLAGS ?= -Iinclude -DOLVI_FMT_PCX -DOLVI_FMT_TGA -DOLVI_FMT_ILBM -DOLVI_FMT_MACPAINT -DOLVI_FMT_PICT -DOLVI_EXPORTER_PNG
LDFLAGS ?=
# Sockets need extra linkage on Windows.
PLATFORM_LIBS ?=

BUILD_DIR := build
SRC_CORE := $(wildcard src/core/*.c)
SRC_PNG := src/exporters/png/png_export.c
SRC_PCX := formats/pcx/pcx.c
SRC_TGA := formats/tga/tga.c
SRC_ILBM := formats/ilbm/ilbm.c
SRC_MACPAINT := formats/macpaint/macpaint.c
SRC_PICT := formats/pict/pict.c
SRC_CLI := apps/cli/main.c
SRC_SERVICE := apps/service/olvi_service.c
SRC_TEST := tests/test_main.c

OBJ_CORE := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_CORE))
OBJ_PNG := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_PNG))
OBJ_PCX := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_PCX))
OBJ_TGA := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_TGA))
OBJ_ILBM := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_ILBM))
OBJ_MACPAINT := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_MACPAINT))
OBJ_PICT := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_PICT))
OBJ_CLI := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_CLI))
OBJ_SERVICE := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_SERVICE))
OBJ_TEST := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_TEST))

all: cli service

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

cli: $(BUILD_DIR)/olvi$(EXE)
$(BUILD_DIR)/olvi$(EXE): $(OBJ_CORE) $(OBJ_PNG) $(OBJ_PCX) $(OBJ_TGA) $(OBJ_ILBM) $(OBJ_MACPAINT) $(OBJ_PICT) $(OBJ_CLI)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

service: $(BUILD_DIR)/olvi-service$(EXE)
$(BUILD_DIR)/olvi-service$(EXE): $(OBJ_CORE) $(OBJ_PNG) $(OBJ_PCX) $(OBJ_TGA) $(OBJ_ILBM) $(OBJ_MACPAINT) $(OBJ_PICT) $(OBJ_SERVICE)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(PLATFORM_LIBS)

test: $(BUILD_DIR)/olvi_tests$(EXE)
	$(BUILD_DIR)/olvi_tests$(EXE)

$(BUILD_DIR)/olvi_tests$(EXE): $(OBJ_CORE) $(OBJ_PNG) $(OBJ_PCX) $(OBJ_TGA) $(OBJ_ILBM) $(OBJ_MACPAINT) $(OBJ_PICT) $(OBJ_TEST)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

clean:
	rm -rf $(BUILD_DIR)
