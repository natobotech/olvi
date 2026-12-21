# OLVI Architecture

## Goals
- Maintainable for 20+ years.
- Zero/few dependencies, portable C (C11, C99-friendly subset).
- Small core separate from interfaces.
- Each format is its own small, optional module.
- Safe by default: every file is untrusted.

## Layers

1. **Core (`src/core/`, `include/olvi/`)**
   - Safe I/O/bounds helpers (`io.c`), checked arithmetic.
   - Error model (`error.c`) — clear code + message, no crashes.
   - Limits (`limits.c`) — hard caps on dimensions/decoded bytes/input size.
   - Canonical image (`image.c`) — RGBA8/RGB8/GRAY8/INDEX8.
   - Registry/dispatch (`registry.c`, `olvi.c`) — detects by content, decodes via module.
   - Module catalog (`catalog.c`) — metadata for the optional UI's download panel.

2. **Format modules (`formats/<name>/`)**
   - Each format implements `OlviFormat` (`probe`, `decode`).
   - Optional at compile time via flags (e.g. `-DOLVI_FMT_PCX`).
   - No UI/file-format assumptions outside module.

3. **Exporters (`src/exporters/<name>/`)**
   - Implement `OlviExporter` (image -> file).
   - PNG exporter is built-in, zero external deps.

4. **Frontends (`apps/`)**
   - `cli` — required, zero deps.
   - `service` + `ui/` — optional local web UI; C HTTP service wraps the core.
   - `viewer` — optional (planned, native WebView or SDL2 behind a boundary).

## Data flow

`file -> bounded reader -> detect(probe) -> decode -> OlviImage -> export(PNG)`

## Safety rules
- Validate headers/structs before use.
- Checked multiplication for width*height*stride/offsets.
- Enforce `OlviLimits` before allocation.
- Bound all reads; treat truncation/overrun as errors.
- Return `OlviError`/message; never crash on bad input.
