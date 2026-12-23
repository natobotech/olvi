> **Beta version:** This is a beta release; breaking changes can happen.

# OLVI (Old Files Viewer)

<p align="center">
  <img src="assets/olvi_logo_v2.svg" alt="OLVI logo" width="128" />
</p>

OLVI is an open-source app that opens old and abandoned file formats and exports them to modern ones.
It is designed to be maintainable for 20+ years.

PICT decode is intentionally deferred (detect-only stub) because QuickDraw is complex; PCX, TGA, IFF/ILBM and MacPaint decode and export to PNG.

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

## License

MIT (see `LICENSE`).
