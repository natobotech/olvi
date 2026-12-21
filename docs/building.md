# Building OLVI

## Requirements
- A C11 compiler (gcc/clang). Tested with MinGW-w64 gcc on Windows.
- Make (optional). No external libraries required for core/CLI/PNG.

## Windows (MinGW-w64)
```powershell
./scripts/build_windows.ps1
./build/olvi.exe formats
./build/olvi_tests.exe
```

## Linux
```sh
./scripts/build_linux.sh
./build/olvi formats
./build/olvi_tests
```

## Manual
```sh
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude -DOLVI_FMT_PCX -DOLVI_EXPORTER_PNG   src/core/*.c src/exporters/png/png_export.c formats/pcx/pcx.c apps/cli/main.c -o build/olvi
```

## Optional format modules
Enable/disable at compile time:
- `-DOLVI_FMT_PCX` (PCX)

Exporter:
- `-DOLVI_EXPORTER_PNG` (built-in PNG)
