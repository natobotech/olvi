# Windows packaging (planned)

Installer will offer:
- Full
- Operational (default)
- Choose Your Own

Module selection maps to `packaging/manifests/modules.json`.

Binaries/components:
- CLI: `olvi.exe`
- Optional local UI: `olvi-service.exe` + `apps/ui/` + `assets/`
- Optional Windows desktop host: `olvi-view.exe` (WebView2; launches `olvi-service.exe`)

Notes:
- Core/CLI/service/format modules/exporters are portable C (no third-party libs).
- The Windows viewer uses .NET + WebView2 runtime.
- PICT is currently detect-only (decode deferred).