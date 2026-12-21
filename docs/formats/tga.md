# TGA (Truevision TARGA)

## Status
Implemented (v1 initial).

## Identification (content-based)
TGA has a weak header (no mandatory magic). OLVI probes conservatively:
- Valid image type (1/2/3/9/10/11)
- Valid dimensions and pixel depth for the type
- Valid color-map fields when present
- Interleave bits must be zero
- File must be large enough for declared header/id/color map/pixel data
- New TGA footer signature `"TRUEVISION-XFILE."` boosts confidence when present

Because identification is structural (not magic-based), detection confidence is
reported modestly unless the footer signature is present.

## Supported (current)
- Uncompressed and RLE: truecolor (2/10), grayscale (3/11), color-mapped (1/9)
- Pixel depths: 15/16/24/32 truecolor, 8 grayscale, 8/15/16 color-mapped indexes
- Color-map depths: 15/16/24/32
- Origin bits (top/bottom, left/right)
- 32-bit alpha (attribute bits 8; also preserved when attr bits are 0)

## Not yet / unsupported (clear error)
- Interleaved images
- 16-bit grayscale (separate gray+alpha) uncommon variant
- Developer/extension areas are ignored

## Safety
- Header/field validation before allocation.
- Pixel/index bounds checked (color-map range, RLE packet counts).
- Decoded size checked against `OlviLimits`.

## References
- Truevision TGA File Format Specification (public spec).
