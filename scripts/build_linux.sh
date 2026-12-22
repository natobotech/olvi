#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
mkdir -p build
CC=${CC:-cc}
CFLAGS="-std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude -DOLVI_FMT_PCX -DOLVI_FMT_TGA -DOLVI_FMT_ILBM -DOLVI_FMT_MACPAINT -DOLVI_FMT_PICT -DOLVI_EXPORTER_PNG"
CORE="src/core/error.c src/core/limits.c src/core/io.c src/core/image.c src/core/registry.c src/core/catalog.c src/core/olvi.c src/exporters/png/png_export.c formats/pcx/pcx.c formats/tga/tga.c formats/ilbm/ilbm.c formats/macpaint/macpaint.c formats/pict/pict.c"
OBJS=""
for f in $CORE; do
  o=build/$(basename ${f%.c}).o
  $CC $CFLAGS -c "$f" -o "$o"
  OBJS="$OBJS $o"
done

$CC $CFLAGS -c apps/cli/main.c -o build/main_cli.o
$CC -std=c11 -Wall -Wextra -Wpedantic -O2 -o build/olvi $OBJS build/main_cli.o

$CC $CFLAGS -c apps/service/olvi_service.c -o build/olvi_service.o
$CC -std=c11 -Wall -Wextra -Wpedantic -O2 -o build/olvi-service $OBJS build/olvi_service.o
echo "Built build/olvi and build/olvi-service"
