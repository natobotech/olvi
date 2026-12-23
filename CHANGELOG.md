# Changelog

## 0.1.0 - 2026-12-21

Initial public release.

- Portable C11 core with bounded I/O, checked limits, and clear errors.
- Format modules (compile-time optional): PCX, TGA, IFF/ILBM, MacPaint.
- PICT module: detect-only stub (full QuickDraw decode deferred).
- PNG exporter (zero-dependency).
- CLI: `detect`, `info`, `export`, `formats`, `version`.
- Optional local web UI + zero-dependency C HTTP service (127.0.0.1 only).
- Optional Windows desktop host (WinForms + WebView2) that launches the local service.
- Module catalog/descriptor packages for the "Get Formats" UI.
- Samples, fixtures, docs, and automated tests.
