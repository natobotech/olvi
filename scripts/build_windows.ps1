$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
New-Item -ItemType Directory -Force -Path build | Out-Null
$cc = if ($env:CC) { $env:CC } else { 'gcc' }
$cflags = @('-std=c11','-Wall','-Wextra','-Wpedantic','-O2','-Iinclude','-DOLVI_FMT_PCX','-DOLVI_FMT_TGA','-DOLVI_FMT_ILBM','-DOLVI_FMT_MACPAINT','-DOLVI_FMT_PICT','-DOLVI_EXPORTER_PNG')

$core = @(
  'src/core/error.c','src/core/limits.c','src/core/io.c','src/core/image.c',
  'src/core/registry.c','src/core/catalog.c','src/core/olvi.c',
  'src/exporters/png/png_export.c','formats/pcx/pcx.c','formats/tga/tga.c','formats/ilbm/ilbm.c','formats/macpaint/macpaint.c','formats/pict/pict.c'
)

$objs = @()
foreach ($f in $core) {
  $o = 'build/' + [IO.Path]::GetFileNameWithoutExtension($f) + '.o'
  $objs += $o
  & $cc @cflags -c $f -o $o
  if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

# CLI
& $cc -std=c11 -Wall -Wextra -Wpedantic -O2 @cflags -c apps/cli/main.c -o build/main_cli.o
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $cc -std=c11 -Wall -Wextra -Wpedantic -O2 -o build/olvi.exe $objs build/main_cli.o
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# Optional UI service (sockets)
& $cc @cflags -c apps/service/olvi_service.c -o build/olvi_service.o
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $cc -std=c11 -Wall -Wextra -Wpedantic -O2 -o build/olvi-service.exe $objs build/olvi_service.o -lws2_32
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Built build/olvi.exe and build/olvi-service.exe"
