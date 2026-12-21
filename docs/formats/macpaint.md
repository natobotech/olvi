# MacPaint

## Status
Implemented (v1 initial).

## Identification (content-based)
MacPaint has no strong magic bytes. OLVI probes conservatively:
- File is at least 512-byte header + data
- File size is within a plausible MacPaint range
- Header looks like a MacPaint header (version `0x00000002` or mostly-zero header)
- PackBits stream at offset 512 decodes to exactly 576x720 bits (51840 bytes)

## Supported (current)
- Classic MacPaint documents: 576x720, 1-bit, PackBits-compressed
- Output as RGBA8 (black/white)

## Not yet / unsupported (clear error)
- MacBinary-wrapped variants that don't contain a plain MacPaint data fork layout (may fail detection)
- Non-standard sizes (MacPaint is fixed-size)

## Safety
- PackBits decode is bounds-checked.
- Output size is fixed and validated against `OlviLimits`.

## References
- Apple MacPaint file format / PackBits (public documentation).
