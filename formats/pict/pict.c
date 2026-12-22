#include "olvi/format.h"
#include "olvi/limits.h"
#include <string.h>

/*
 * Apple PICT (QuickDraw picture) - stub module (v0).
 *
 * PICT is a QuickDraw opcode stream (can include vector drawing, text, bitmaps,
 * and JPEG-compressed data in later variants). It is complex and risky to parse
 * without a large corpus and careful bounds handling.
 *
 * This module intentionally provides:
 *  - conservative detection for common PICT v1/v2 files
 *  - a clear, safe "not implemented" decode error
 *
 * Full PICT decoding is deferred until there is a dedicated, well-tested
 * implementation with real-world samples.
 */

static int read_u16be_at(const uint8_t *p, uint16_t *out) {
    *out = (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
    return 1;
}

static int looks_like_pict(const uint8_t *buf, size_t size, int *version) {
    uint16_t v1op;
    uint16_t v2op1;
    uint16_t v2verop;
    uint16_t v2ver;
    if (version) *version = 0;
    if (!buf || size < 512 + 2) return 0;

    /* PICT files commonly have a 512-byte header (often zero for file images). */
    /* PICT v1: 2-byte picture size (may be 0) then picFrame (8 bytes) then opcode 0x11 0x01 (clip). */
    read_u16be_at(buf + 512 + 10, &v1op); /* offset 512 + 2(size) + 8(frame) */
    if (v1op == 0x1101) {
        /* basic frame sanity: top/left/right/bottom as signed 16-bit */
        int16_t top = (int16_t)(((uint16_t)buf[512 + 2] << 8) | buf[512 + 3]);
        int16_t left = (int16_t)(((uint16_t)buf[512 + 4] << 8) | buf[512 + 5]);
        int16_t bottom = (int16_t)(((uint16_t)buf[512 + 6] << 8) | buf[512 + 7]);
        int16_t right = (int16_t)(((uint16_t)buf[512 + 8] << 8) | buf[512 + 9]);
        if (right > left && bottom > top) {
            if (version) *version = 1;
            return 1;
        }
    }

    /* PICT v2: 2-byte size (0), picFrame (8), then 0x0011 (VersionOp), then version opcode 0x02FF, version 2 */
    if (size >= 512 + 2 + 8 + 2 + 2 + 2) {
        read_u16be_at(buf + 512 + 10, &v2op1);
        read_u16be_at(buf + 512 + 12, &v2verop);
        read_u16be_at(buf + 512 + 14, &v2ver);
        if (v2op1 == 0x0011 && v2verop == 0x02FF && (v2ver == 0x0002 || v2ver == 0x0001)) {
            if (version) *version = 2;
            return 1;
        }
        /* Some PICT v2 use extended version op 0x02FF 0x0002 0x0C00 ... handle 0x0011 0x02FF prefix */
        if (v2op1 == 0x0011 && v2verop == 0x02FF) {
            if (version) *version = 2;
            return 1;
        }
    }
    return 0;
}

static OlviError probe_pict(OlviReader *r, int *confidence, OlviErrorInfo *err) {
    uint8_t buf[530];
    size_t n = 0;
    int version = 0;
    (void)err;
    if (!r || !confidence) return OLVI_ERR_INVALID_ARG;
    *confidence = 0;
    if (r->size < 524) return OLVI_ERR_UNKNOWN_FORMAT;
    n = r->size < sizeof(buf) ? r->size : sizeof(buf);
    memcpy(buf, r->data, n);
    if (!looks_like_pict(buf, n, &version)) return OLVI_ERR_UNKNOWN_FORMAT;
    *confidence = (version == 2) ? 70 : 60;
    return OLVI_OK;
}

static OlviError decode_pict(OlviReader *r, OlviImage *img,
                             const OlviLimits *limits, OlviErrorInfo *err) {
    int version = 0;
    uint8_t buf[530];
    size_t n;
    (void)img;
    (void)limits;
    if (!r) return OLVI_ERR_INVALID_ARG;
    n = r->size < sizeof(buf) ? r->size : sizeof(buf);
    if (n < 524 || !looks_like_pict((memcpy(buf, r->data, n), buf), n, &version)) {
        olvi_error_set(err, OLVI_ERR_UNKNOWN_FORMAT, "not a supported PICT file");
        return OLVI_ERR_UNKNOWN_FORMAT;
    }
    olvi_error_set(err, OLVI_ERR_UNSUPPORTED,
        "PICT is recognized but decoding is not implemented yet (QuickDraw format is complex/deferred)");
    return OLVI_ERR_UNSUPPORTED;
}

const OlviFormat olvi_format_pict = {
    "pict",
    "Apple PICT",
    "pict,pct,pic",
    probe_pict,
    decode_pict
};
