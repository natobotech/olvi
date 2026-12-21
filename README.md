# OLVI (Old Files Viewer)

OLVI is an open-source app that opens old and abandoned file formats and exports them to modern ones.
It is designed to be maintainable for 20+ years.

## Status (v0 / step 1 scaffold)

- Core + CLI skeleton: **in progress**.
- Formats: **PCX planned first** (not implemented yet).
- Export: **PNG planned first**.

## Goals

- **Zero/few dependencies** and portable C (C11, C99-friendly subset).
- **Small core** that loads files and modules, separate from the interface.
- **Each format is its own small, optional module**.
- **CLI first**, then a simple viewer.
- **Windows and Linux first**, with Mac/phones/older systems later.
- **Safe by default**: every file is untrusted; checked sizes/bounds; clear errors (no crashes).

## Planned layout

See `docs/architecture.md` and `docs/building.md`.

## Installer choices (planned)

- **Full** — core + CLI + viewer + all stable format modules.
- **Operational (default)** — core + CLI + viewer + common/safe image modules.
- **Choose Your Own** — select format modules.

## License

MIT (see `LICENSE`).
