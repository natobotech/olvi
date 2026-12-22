$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root 'build'
New-Item -ItemType Directory -Force -Path $build | Out-Null

$flags = @('-std=c11','-Wall','-Wextra','-Wpedantic','-O2','-Iinclude','-DOLVI_FMT_PCX','-DOLVI_FMT_TGA','-DOLVI_FMT_ILBM','-DOLVI_FMT_MACPAINT','-DOLVI_FMT_PICT','-DOLVI_EXPORTER_PNG')
$src = @(
  'src/core/error.c','src/core/limits.c','src/core/io.c','src/core/image.c',
  'src/core/registry.c','src/core/catalog.c','src/core/olvi.c',
  'src/exporters/png/png_export.c','formats/pcx/pcx.c','formats/tga/tga.c','formats/ilbm/ilbm.c','formats/macpaint/macpaint.c','formats/pict/pict.c',
  'tests/test_main.c'
)
$objs = @()
foreach ($f in $src) {
  $o = Join-Path $build ((Split-Path $f -LeafBase) + '_test.o')
  $objs += $o
  & gcc @flags -c (Join-Path $root $f) -o $o
  if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
& gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -o (Join-Path $build 'olvi_tests.exe') $objs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& (Join-Path $build 'olvi_tests.exe')
exit $LASTEXITCODE
