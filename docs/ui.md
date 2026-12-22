# Optional UI

OLVI's core, CLI, PNG exporter and format modules are plain C and work without any UI.
The optional UI is a small local web app served by a tiny C HTTP service. It is
**not required** to use OLVI.

## Why a local web UI

- One codebase for Windows and Linux; no GUI toolkit dependency.
- The service is a thin wrapper around the same C core the CLI uses.
- The UI can be opened in a browser now and embedded in a native WebView host later
  without changing the API.

An optional native Windows host (`apps/viewer-win`, WinForms + WebView2) can
start `olvi-service.exe` and display the same UI in a desktop window.

## Run it

```powershell
# from the repository root
./scripts/build_windows.ps1
.\build\olvi-service.exe 8787
```

Then open <http://127.0.0.1:8787/>.

Linux:

```sh
./scripts/build_linux.sh
./build/olvi-service 8787
```

Optional Windows desktop host (WebView2):

```powershell
.\scripts\build_windows.ps1
dotnet build .\apps\viewer-win\Olvi.Viewer.csproj -c Release
.\apps\viewer-win\bin\Release\net10.0-windows\olvi-view.exe
```

The viewer finds `build/olvi-service.exe`, starts it on a random loopback port,
and opens the UI in WebView2. It requires the Microsoft Edge WebView2 runtime.

The service binds **127.0.0.1 only** and has no authentication; do not expose it
to a network. Stop it with Ctrl+C.

### Configuration

| Env var | Default | Meaning |
|---|---|---|
| `OLVI_UI_DIR` | `apps/ui` | directory with `index.html`, `style.css`, `app.js` |
| `OLVI_ASSETS_DIR` | `assets` | directory served under `/assets/` |
| `OLVI_MODULES_DIR` | `build/modules` | where downloaded module packages and exports go |
| `OLVI_PACKAGES_DIR` | `packaging/modules` | bundled module packages offered for download |

## What it can do

- **Open a file** by picking or dropping it. Detection is content-based.
- Show detected format, dimensions, pixel format and decoded byte count.
- **Export to PNG** — the browser downloads the PNG returned by the core.
- **Get Formats** — browse the module catalog, see what is built in, download
  available module packages, and remove them again. (Packages are descriptors; built-in decoders are compiled into the binary.)

## HTTP API

All `/api/*` responses are JSON unless noted.

| Method | Path | Purpose |
|---|---|---|
| GET | `/api/status` | version, enabled format/exporter counts |
| GET | `/api/formats` | compiled-in formats and exporters |
| GET | `/api/modules` | catalog with `builtin` / `installed` flags |
| GET | `/api/module/install?id=<id>` | copy a bundled package into the modules dir |
| GET | `/api/module/remove?id=<id>` | remove a locally installed package |
| POST | `/api/detect` | raw file bytes -> detected format |
| POST | `/api/info` | raw file bytes -> decoded image info |
| POST | `/api/preview` | raw file bytes -> PNG bytes (`Content-Disposition: inline`, for the UI preview) |
| POST | `/api/export` | raw file bytes -> PNG bytes (`Content-Disposition: attachment`) |

Errors are returned as `{"ok":false,"error":"..."}` with an appropriate status code.
Decode failures from bad files are returned as `{"ok":false,"error":"..."}` with
HTTP 200: the request was valid, the file was not.

## Module packages

A `.olvimod` file is a small JSON descriptor (not executable code):

```json
{
  "id": "tga",
  "name": "Truevision TGA",
  "version": "26.12.21",
  "build_flag": "-DOLVI_FMT_TGA",
  "source": "formats/tga/tga.c",
  "status": "built-in",
  "description": "..."
}
```

Downloading a package records it under `OLVI_MODULES_DIR`. Format decoders are
still compile-time modules in this version, so a downloaded package is a record
of what to enable/build — it does not execute code. Catalog metadata lives in
`src/core/catalog.c` (`OlviModuleInfo`); the packaging manifest is in
`packaging/manifests/modules.json`.

## Safety

- The server listens on loopback only.
- Static file paths reject `..` and absolute/backslash paths.
- Upload size is capped (64 MiB); static files are capped (16 MiB).
- All decoding uses the same bounds-checked core as the CLI.
- No shell-outs, no dynamic code loading, no external libraries.
