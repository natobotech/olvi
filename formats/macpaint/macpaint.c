#include "olvi/format.h"
#include "olvi/limits.h"
#include <string.h>
#include <stdlib.h>

/*
 * MacPaint decoder (v1).
 *
 * Classic Macintosh MacPaint document:
 *  - 512-byte header (usually mostly zero; patterns may contain MacBinary remnants)
 *  - PackBits-compressed 1-bit bitmap, 576 x 720 pixels (72 bytes/row)
 *
 * Detection is structural (no strong magic): header+PackBits stream must decode to
 * exactly 51840 bytes.
 */

#define MACPAINT_WIDTH 576u
#define MACPAINT_HEIGHT 720u
#define MACPAINT_ROW_BYTES 72u
#define MACPAINT_HEADER 512u
#define MACPAINT_IMAGE_BYTES (MACPAINT_ROW_BYTES * MACPAINT_HEIGHT) /* 51840 */

static OlviError packbits_decode_count(const uint8_t *src, size_t src_size,
                                       size_t *consumed, size_t expected) {
    size_t i = 0;
    size_t out = 0;
    while (i < src_size && out < expected) {
        int8_t n = (int8_t)src[i++];
        if (n >= 0) {
            size_t count = (size_t)n + 1u;
            if (i + count > src_size) return OLVI_ERR_TRUNCATED;
            if (out + count > expected) return OLVI_ERR_BAD_DATA;
            i += count;
            out += count;
        } else if (n != -128) {
            size_t count = (size_t)(-n) + 1u;
            if (i >= src_size) return OLVI_ERR_TRUNCATED;
            if (out + count > expected) return OLVI_ERR_BAD_DATA;
            i += 1;
            out += count;
        }
        /* -128 no-op */
    }
    if (out != expected) return OLVI_ERR_TRUNCATED;
    if (consumed) *consumed = i;
    return OLVI_OK;
}

static OlviError packbits_decode(const uint8_t *src, size_t src_size,
                                 uint8_t *dst, size_t dst_size) {
    size_t i = 0;
    size_t out = 0;
    while (i < src_size && out < dst_size) {
        int8_t n = (int8_t)src[i++];
        if (n >= 0) {
            size_t count = (size_t)n + 1u;
            if (i + count > src_size) return OLVI_ERR_TRUNCATED;
            if (out + count > dst_size) return OLVI_ERR_BAD_DATA;
            memcpy(dst + out, src + i, count);
            i += count;
            out += count;
        } else if (n != -128) {
            size_t count = (size_t)(-n) + 1u;
            uint8_t v;
            if (i >= src_size) return OLVI_ERR_TRUNCATED;
            if (out + count > dst_size) return OLVI_ERR_BAD_DATA;
            v = src[i++];
            memset(dst + out, v, count);
            out += count;
        }
    }
    if (out != dst_size) return OLVI_ERR_TRUNCATED;
    return OLVI_OK;
}

static int looks_like_macpaint_header(const uint8_t *h, size_t size) {
    /* Common MacPaint files start with version 0x00000002 or an all-zero header.
     * There is no strong magic, so be conservative to avoid false positives. */
    uint32_t v = ((uint32_t)h[0] << 24) | ((uint32_t)h[1] << 16) | ((uint32_t)h[2] << 8) | (uint32_t)h[3];
    size_t i;
    size_t zero = 0;
    if (v == 0x00000002u) return 1;
    if (v != 0x00000000u) return 0;
    /* all-zero first dword: require the rest of header to be mostly zero */
    for (i = 4; i < 512 && i < size; i++) {
        if (h[i] == 0) zero++;
    }
    return zero >= 400;
}

static OlviError probe_macpaint(OlviReader *r, int *confidence, OlviErrorInfo *err) {
    size_t consumed = 0;
    OlviError e;
    (void)err;
    if (!r || !confidence) return OLVI_ERR_INVALID_ARG;
    *confidence = 0;
    if (r->size < MACPAINT_HEADER + 10) return OLVI_ERR_UNKNOWN_FORMAT;
    /* MacPaint files are typically <= ~100KB. Avoid expensive probe on huge files. */
    if (r->size > 512u + MACPAINT_IMAGE_BYTES * 2u) return OLVI_ERR_UNKNOWN_FORMAT;
    if (!looks_like_macpaint_header(r->data, r->size)) return OLVI_ERR_UNKNOWN_FORMAT;

    e = packbits_decode_count(r->data + MACPAINT_HEADER, r->size - MACPAINT_HEADER,
                              &consumed, MACPAINT_IMAGE_BYTES);
    if (e != OLVI_OK) return OLVI_ERR_UNKNOWN_FORMAT;

    /* Strong structural match. */
    *confidence = 75;
    if (r->data[0] == 0 && r->data[1] == 0 && r->data[2] == 0 && r->data[3] == 2) *confidence = 85;
    /* if consumed uses most of file, a bit more confident */
    if (MACPAINT_HEADER + consumed == r->size) *confidence += 5;
    if (*confidence > 100) *confidence = 100;
    return OLVI_OK;
}

static OlviError decode_macpaint(OlviReader *r, OlviImage *img,
                                 const OlviLimits *limits, OlviErrorInfo *err) {
    OlviError e;
    uint8_t *bits = NULL;
    uint32_t y;

    if (!r || !img || !limits) return OLVI_ERR_INVALID_ARG;
    if (r->size < MACPAINT_HEADER + 1) {
        olvi_error_set(err, OLVI_ERR_TRUNCATED, "truncated MacPaint file");
        return OLVI_ERR_TRUNCATED;
    }
    if (olvi_limits_check_image(limits, MACPAINT_WIDTH, MACPAINT_HEIGHT, 4) != 0) {
        olvi_error_set(err, OLVI_ERR_LIMIT, "MacPaint image exceeds safety limits");
        return OLVI_ERR_LIMIT;
    }
    bits = (uint8_t *)malloc(MACPAINT_IMAGE_BYTES);
    if (!bits) { olvi_error_set(err, OLVI_ERR_NOMEM, "out of memory decoding MacPaint"); return OLVI_ERR_NOMEM; }

    e = packbits_decode(r->data + MACPAINT_HEADER, r->size - MACPAINT_HEADER,
                        bits, MACPAINT_IMAGE_BYTES);
    if (e != OLVI_OK) {
        free(bits);
        olvi_error_set(err, e, "invalid MacPaint PackBits data");
        return e;
    }

    e = olvi_image_alloc(img, MACPAINT_WIDTH, MACPAINT_HEIGHT, OLVI_PIX_RGBA8, limits);
    if (e != OLVI_OK) {
        free(bits);
        olvi_error_set(err, e, "failed to allocate image");
        return e;
    }

    for (y = 0; y < MACPAINT_HEIGHT; y++) {
        uint32_t x;
        const uint8_t *row = bits + (size_t)y * MACPAINT_ROW_BYTES;
        uint8_t *dst = img->pixels + (size_t)y * img->stride;
        for (x = 0; x < MACPAINT_WIDTH; x++) {
            uint8_t byte = row[x / 8u];
            uint8_t bit = (uint8_t)(7u - (x % 8u));
            uint8_t v = (byte & (1u << bit)) ? 0 : 255; /* 1=black in MacPaint */
            dst[x * 4u + 0] = v;
            dst[x * 4u + 1] = v;
            dst[x * 4u + 2] = v;
            dst[x * 4u + 3] = 255;
        }
    }

    free(bits);
    return OLVI_OK;
}

const OlviFormat olvi_format_macpaint = {
    "macpaint",
    "MacPaint",
    "pnt,mac,paint",
    probe_macpaint,
    decode_macpaint
};
