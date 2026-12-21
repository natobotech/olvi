# Security / untrusted input

Every input file is treated as untrusted.

- **No unchecked sizes:** width/height/stride/offsets use checked arithmetic; overflow => error.
- **Hard limits:** default max dimensions/pixels/decoded bytes/input bytes (`src/core/limits.c`). Over-limit => `OLVI_ERR_LIMIT`.
- **Bounded reads:** all reads go through `OlviReader` bounds checks; truncation => `OLVI_ERR_TRUNCATED`.
- **Validation:** magic/header/field validation before allocation/decoding.
- **No crashes on bad files:** functions return `OlviError` + `OlviErrorInfo` message.
- **Memory:** allocations checked; owned buffers freed on all error paths.

Report issues with a reproducer sample when possible.
