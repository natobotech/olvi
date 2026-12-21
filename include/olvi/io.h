#ifndef OLVI_IO_H
#define OLVI_IO_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "olvi/error.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A bounded, seekable read view over a file or memory buffer. */
typedef struct OlviReader {
    const uint8_t *data;
    size_t size;
    size_t pos;
    uint8_t *owned;      /* non-NULL when reader owns the buffer */
} OlviReader;

OlviError olvi_reader_from_file(OlviReader *r, FILE *fp, size_t max_file_bytes, size_t *out_size);
OlviError olvi_reader_from_memory(OlviReader *r, const uint8_t *data, size_t size);
void olvi_reader_free(OlviReader *r);

size_t olvi_reader_remaining(const OlviReader *r);
OlviError olvi_reader_seek(OlviReader *r, size_t pos);
OlviError olvi_reader_skip(OlviReader *r, size_t n);
OlviError olvi_reader_read(OlviReader *r, void *dst, size_t n);
OlviError olvi_reader_read_u8(OlviReader *r, uint8_t *out);
OlviError olvi_reader_read_u16le(OlviReader *r, uint16_t *out);
OlviError olvi_reader_read_u16be(OlviReader *r, uint16_t *out);
OlviError olvi_reader_read_u32le(OlviReader *r, uint32_t *out);
OlviError olvi_reader_read_u32be(OlviReader *r, uint32_t *out);

/* Checked multiplication/size helpers. Return 0 on overflow. */
int olvi_mul_size(size_t a, size_t b, size_t *out);
int olvi_add_size(size_t a, size_t b, size_t *out);

#ifdef __cplusplus
}
#endif
#endif
