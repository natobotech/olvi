# OLVI (Old Files Viewer)

<p align="center">
  <img src="assets/banner.png" alt="OLVI - Old Files Viewer" width="100%" />
</p>

<p align="center">
  <img src="assets/olvi_logo_v2.svg" alt="OLVI logo" width="128" />
</p>

OLVI is an open-source app that opens old and abandoned file formats and exports them to modern ones.
It is designed to be maintainable for 20+ years.

## Status (v1 / PCX)

- Core + CLI: **working**.
- Formats: **PCX (v1 initial)**.
- Export: **PNG**.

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

## Planned layout

See `docs/architecture.md` and `docs/building.md`.

## Installer choices (planned)

- **Full** — core + CLI + viewer + all stable format modules.
- **Operational (default)** — core + CLI + viewer + common/safe image modules.
- **Choose Your Own** — select format modules.

## License

MIT (see `LICENSE`).
