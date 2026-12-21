# IFF / ILBM (Amiga InterLeaved BitMap)

## Status
Implemented (v1 initial).

## Identification (content-based)
- IFF container: `FORM` + size + form type `ILBM`
- Probe confidence is high for `FORM .... ILBM` (PBM form is recognized but reported unsupported by decoder)

## Supported (current)
- Chunks: `BMHD`, `CMAP`, `BODY` (other chunks skipped safely)
- Planar bitmaps, 1-8 planes with palette (CMAP)
- 24-bit planar (24 planes) and 25-plane (24-bit + alpha plane)
- Compression: 0 (none), 1 (ByteRun1 RLE)
- Masking: none, transparent color, lasso; mask plane (type 1) skipped/used as alpha where applicable

## Not yet / unsupported (clear error)
- HAM / HALFBRITE / other special CAMG-dependent modes
- PBM/ACBM forms
- >8 planes other than 24/25 truecolor

## Safety
- Chunk sizes are bounds-checked against the reader.
- Row/plane sizes use checked arithmetic.
- ByteRun1 decode checks source/ destination bounds.
- Decoded image size checked against `OlviLimits`.

## References
- EA IFF 85 / ILBM specification (public spec).
