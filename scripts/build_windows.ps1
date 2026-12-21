$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
New-Item -ItemType Directory -Force -Path build | Out-Null
$cc = if ($env:CC) { $env:CC } else { 'gcc' }
$src = @(
  'src/core/error.c','src/core/limits.c','src/core/io.c','src/core/image.c','src/core/registry.c','src/core/olvi.c',
  'src/exporters/png/png_export.c','formats/pcx/pcx.c','apps/cli/main.c'
)
$objs = @()
foreach ($f in $src) {
  $o = 'build/' + [IO.Path]::GetFileNameWithoutExtension($f) + '.o'
  $objs += $o
  & $cc -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude -DOLVI_FMT_PCX -DOLVI_EXPORTER_PNG -c $f -o $o
  if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
& $cc -std=c11 -Wall -Wextra -Wpedantic -O2 -o build/olvi.exe $objs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host "Built build/olvi.exe"
