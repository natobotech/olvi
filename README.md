# OLVI (Old Files Viewer)

<p align="center">
  <img src="assets/banner.png" alt="OLVI - Old Files Viewer" width="100%" />
</p>

<p align="center">
  <img src="assets/olvi_logo_v2.svg" alt="OLVI logo" width="128" />
</p>

OLVI is an open-source app that opens old and abandoned file formats and exports them to modern ones.
It is designed to be maintainable for 20+ years.

PICT decode is intentionally deferred (detect-only stub) because QuickDraw is complex; the rest of the listed formats decode and export to PNG.

## Status (v0.1.0)

- Core + CLI: **working**.
- Formats: **PCX (v1), TGA (v1), IFF/ILBM (v1), MacPaint (v1)**. **PICT**: detect-only stub (decode deferred).
- Export: **PNG**.
- Optional UI: **working** (local web UI + zero-dep C service, with preview and a Get Formats module manager).
- Optional Windows host: **working** (WinForms + WebView2, launches the local service).

See CHANGELOG.md.

## Goals

- **Zero/few dependencies** and portable C (C11, C99-friendly subset).
- **Small core** that loads files and modules, separate from the interface.
- **Each format is its own small, optional module**.
- **CLI first**, then a simple viewer.
- **Windows and Linux first**, with Mac/phones/older systems later.
- **Safe by default**: every file is untrusted; checked sizes/bounds; clear errors (no crashes).

## Quick start

```sh
# build (Windows PowerShell)
./scripts/build_windows.ps1

# detect / info / export
./build/olvi.exe detect samples/pcx/minimal_2x2_8bit.pcx
./build/olvi.exe info samples/pcx/minimal_2x2_8bit.pcx
./build/olvi.exe export samples/pcx/minimal_2x2_8bit.pcx out.png
```

## Optional UI

The CLI does not need it, but an optional local web UI can open files, show info,
export PNGs and download additional format packages:

```powershell
./scripts/build_windows.ps1
.\build\olvi-service.exe 8787
# open http://127.0.0.1:8787/
```

Optional Windows desktop host (WebView2, starts the same local service):

```powershell
dotnet build .\apps\viewer-win\Olvi.Viewer.csproj -c Release
.\apps\viewer-win\bin\Release\net10.0-windows\olvi-view.exe
```

See `docs/ui.md` for configuration, the HTTP API and module package format.

## Planned layout

See `docs/architecture.md`, `docs/building.md` and `docs/ui.md`.

## Installer choices (planned)

- **Full** — core + CLI + viewer + all stable format modules (PICT is detect-only).
- **Operational (default)** — core + CLI + viewer + common/safe image modules.
- **Choose Your Own** — select format modules.

PICT decode remains deferred (complex/QuickDraw-heavy); the module currently
detects common v1/v2 files and returns a clear unsupported error. New formats
should be added as small modules, one at a time, with samples/fixtures/docs/tests.

## License

MIT (see `LICENSE`).
