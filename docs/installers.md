# Installer choices (planned)

OLVI defines module selections for packaging:

- **Full**: core + CLI + viewer + all stable format modules.
- **Operational (default)**: core + CLI + viewer + common/safe stable image modules.
- **Choose Your Own**: user selects format modules.

Mapping is tracked in `packaging/manifests/modules.json`.
Build flags select modules (`OLVI_FMT_*`).
