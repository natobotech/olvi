# Apple PICT

## Status
Stub (detection only). Full decode is **deferred**.

## Why deferred
PICT is a QuickDraw opcode stream. It can contain vector drawing, multiple bit
depths, regions, text, and (PICT v2) compressed bitmap opcodes (including JPEG).
Safe, complete decoding requires a large real-world corpus and careful bounds
handling. A partial decoder that guesses is worse than a clear error.

## Current behavior
- **Detects** common PICT v1/v2 files using conservative structural checks
  (512-byte header + picFrame + version opcodes).
- **Decode** returns a clear `unsupported` error: "PICT is recognized but decoding
  is not implemented yet ..."

## Next implementation steps (when resumed)
- Collect licensed real-world PICT v1/v2 samples and fixtures.
- Parse opcodes with strict bounds and a max-opcount limit.
- Support bitmap PICT (PackBits/DirectBits) before vector replay.
- Treat JPEG-compressed QuickDraw opcodes as a separate, explicit capability.

## References
- Apple QuickDraw / PICT (Inside Macintosh, public documentation).