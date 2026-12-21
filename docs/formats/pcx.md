# PCX (ZSoft Paintbrush)

## Status
Implemented (v1 initial).

## Identification (content-based)
- Byte 0: manufacturer = 0x0A (ZSoft)
- Byte 1: version common values (0,2,3,4,5)
- Byte 2: encoding 0/1
- Basic header sanity checks (dimensions, bpp, planes, bytes_per_line)

## Supported (current)
- Encoding: RLE (1) and uncompressed (0)
- 8 bpp, 1 plane: grayscale or VGA 256-color palette (palette marker 0x0C at end)
- 8 bpp, 3 planes: 24-bit RGB planar
- 1 bpp, 1 plane: monochrome (header palette when present, else bit meaning)
- 1 bpp, 4 planes: 16-color planar using 16-color header palette
- 1 bpp, 3 planes: 8-color planar using header palette
- 4 bpp, 1 plane: 16-color using header palette

## Not yet / unsupported (clear error)
- Unusual plane/bpp combinations not listed above.
- Nonstandard/corrupt RLE streams.

## Safety
- Dimensions and bytes_per_line validated.
- RLE decode bounds-checked (no overrun).
- Decoded image size checked against `OlviLimits`.

## References
- ZSoft PCX File Format Technical Reference Manual (common public spec).
