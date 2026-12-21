#include "olvi/io.h"
#include <string.h>
#include <stdlib.h>

int olvi_mul_size(size_t a, size_t b, size_t *out) {
    if (!out) return 0;
    if (a != 0 && b > SIZE_MAX / a) return 0;
    *out = a * b;
    return 1;
}

int olvi_add_size(size_t a, size_t b, size_t *out) {
    if (!out) return 0;
    if (b > SIZE_MAX - a) return 0;
    *out = a + b;
    return 1;
}

OlviError olvi_reader_from_file(OlviReader *r, FILE *fp, size_t max_file_bytes, size_t *out_size) {
    long end;
    size_t size;
    uint8_t *buf;
    size_t nread;
    if (!r || !fp) return OLVI_ERR_INVALID_ARG;
    memset(r, 0, sizeof(*r));
    if (fseek(fp, 0, SEEK_END) != 0) return OLVI_ERR_IO;
    end = ftell(fp);
    if (end < 0) return OLVI_ERR_IO;
    size = (size_t)end;
    if (size > max_file_bytes) return OLVI_ERR_LIMIT;
    if (fseek(fp, 0, SEEK_SET) != 0) return OLVI_ERR_IO;
    buf = (uint8_t *)malloc(size ? size : 1);
    if (!buf) return OLVI_ERR_NOMEM;
    nread = fread(buf, 1, size, fp);
    if (nread != size) {
        free(buf);
        return OLVI_ERR_IO;
    }
    r->data = buf;
    r->size = size;
    r->pos = 0;
    r->owned = buf;
    if (out_size) *out_size = size;
    return OLVI_OK;
}

OlviError olvi_reader_from_memory(OlviReader *r, const uint8_t *data, size_t size) {
    if (!r || (!data && size != 0)) return OLVI_ERR_INVALID_ARG;
    r->data = data;
    r->size = size;
    r->pos = 0;
    r->owned = NULL;
    return OLVI_OK;
}

void olvi_reader_free(OlviReader *r) {
    if (!r) return;
    free(r->owned);
    r->data = NULL;
    r->owned = NULL;
    r->size = 0;
    r->pos = 0;
}

size_t olvi_reader_remaining(const OlviReader *r) {
    if (!r || r->pos > r->size) return 0;
    return r->size - r->pos;
}

OlviError olvi_reader_seek(OlviReader *r, size_t pos) {
    if (!r) return OLVI_ERR_INVALID_ARG;
    if (pos > r->size) return OLVI_ERR_TRUNCATED;
    r->pos = pos;
    return OLVI_OK;
}

OlviError olvi_reader_skip(OlviReader *r, size_t n) {
    if (!r) return OLVI_ERR_INVALID_ARG;
    if (n > r->size - r->pos) return OLVI_ERR_TRUNCATED;
    r->pos += n;
    return OLVI_OK;
}

OlviError olvi_reader_read(OlviReader *r, void *dst, size_t n) {
    if (!r || (!dst && n != 0)) return OLVI_ERR_INVALID_ARG;
    if (n > r->size - r->pos) return OLVI_ERR_TRUNCATED;
    if (n) memcpy(dst, r->data + r->pos, n);
    r->pos += n;
    return OLVI_OK;
}

OlviError olvi_reader_read_u8(OlviReader *r, uint8_t *out) {
    return olvi_reader_read(r, out, 1);
}

OlviError olvi_reader_read_u16le(OlviReader *r, uint16_t *out) {
    uint8_t b[2];
    OlviError err = olvi_reader_read(r, b, 2);
    if (err != OLVI_OK) return err;
    *out = (uint16_t)((uint16_t)b[0] | ((uint16_t)b[1] << 8));
    return OLVI_OK;
}

OlviError olvi_reader_read_u16be(OlviReader *r, uint16_t *out) {
    uint8_t b[2];
    OlviError err = olvi_reader_read(r, b, 2);
    if (err != OLVI_OK) return err;
    *out = (uint16_t)(((uint16_t)b[0] << 8) | (uint16_t)b[1]);
    return OLVI_OK;
}

OlviError olvi_reader_read_u32le(OlviReader *r, uint32_t *out) {
    uint8_t b[4];
    OlviError err = olvi_reader_read(r, b, 4);
    if (err != OLVI_OK) return err;
    *out = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
    return OLVI_OK;
}

OlviError olvi_reader_read_u32be(OlviReader *r, uint32_t *out) {
    uint8_t b[4];
    OlviError err = olvi_reader_read(r, b, 4);
    if (err != OLVI_OK) return err;
    *out = ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | (uint32_t)b[3];
    return OLVI_OK;
}
