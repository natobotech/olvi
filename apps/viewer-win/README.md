# OLVI Windows Viewer (optional)

Small native Windows host for the OLVI local web UI.

- Uses **WebView2** (Microsoft Edge runtime) for the UI.
- Starts the zero-dependency C service (`build/olvi-service.exe`) on a local loopback port.
- All decoding/exporting still happens in the OLVI C core.

## Build

Build the C service first (from repo root):

```powershell
.\scripts\build_windows.ps1
```

Then build the viewer:

```powershell
dotnet build .\apps\viewer-win\Olvi.Viewer.csproj -c Release
```

Run:

```powershell
.\apps\viewer-win\bin\Release\net10.0-windows\olvi-view.exe
```

## Notes

- Requires the Microsoft Edge WebView2 runtime (common on Windows; Evergreen runtime).
- The viewer binds only to `127.0.0.1` via the local service.
- This is an optional convenience host. The web UI (`olvi-service.exe` + browser) remains supported.
