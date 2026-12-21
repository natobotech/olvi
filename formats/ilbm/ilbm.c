#include "olvi/format.h"
#include "olvi/limits.h"
#include <string.h>
#include <stdlib.h>

/*
 * IFF/ILBM (Amiga InterLeaved BitMap) decoder - v1.
 *
 * Supported:
 *  - FORM ILBM, chunks BMHD/CMAP/BODY (others skipped)
 *  - Planar bitmaps, 1-8 planes (indexed), 24-bit (3*8 planes)
 *  - Compression 0 (none) and 1 (ByteRun1)
 *  - Masking: none/transparent-color/lasoo treated as no extra mask plane;
 *             has-mask (1) supported by skipping mask plane
 *
 * Not supported (clear error): HAM/HALFBRITE special modes, PBM/ACBM forms,
 * >8 planes non-24bit, weird compression.
 */

typedef struct Bmhd {
    uint16_t w, h;
    int16_t x, y;
    uint8_t planes;
    uint8_t masking;
    uint8_t compression;
    uint8_t pad1;
    uint16_t transparent;
    uint8_t x_aspect, y_aspect;
    int16_t page_w, page_h;
    int have;
} Bmhd;

static uint32_t read_u32be_mem(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static OlviError probe_ilbm(OlviReader *r, int *confidence, OlviErrorInfo *err) {
    uint8_t hdr[12];
    OlviError e;
    (void)err;
    if (!r || !confidence) return OLVI_ERR_INVALID_ARG;
    *confidence = 0;
    if (r->size < 12) return OLVI_ERR_UNKNOWN_FORMAT;
    e = olvi_reader_read(r, hdr, 12);
    if (e != OLVI_OK) return OLVI_ERR_UNKNOWN_FORMAT;
    if (memcmp(hdr, "FORM", 4) != 0) return OLVI_ERR_UNKNOWN_FORMAT;
    if (memcmp(hdr + 8, "ILBM", 4) != 0 && memcmp(hdr + 8, "PBM ", 4) != 0) return OLVI_ERR_UNKNOWN_FORMAT;
    /* size sanity */
    {
        uint32_t sz = read_u32be_mem(hdr + 4);
        if (sz < 4) return OLVI_ERR_UNKNOWN_FORMAT;
        /* FORM size is file-8 usually; allow some slack */
        if ((size_t)sz + 8 > r->size + 1 && (size_t)sz > r->size) {
            /* could be truncated but still looks like ilbm */
        }
    }
    *confidence = memcmp(hdr + 8, "ILBM", 4) == 0 ? 95 : 90;
    return OLVI_OK;
}

static OlviError read_chunk_header(OlviReader *r, uint8_t id[4], uint32_t *size, int *eof) {
    OlviError e;
    *eof = 0;
    if (olvi_reader_remaining(r) == 0) { *eof = 1; return OLVI_OK; }
    if (olvi_reader_remaining(r) < 8) return OLVI_ERR_TRUNCATED;
    e = olvi_reader_read(r, id, 4); if (e) return e;
    e = olvi_reader_read_u32be(r, size); if (e) return e;
    return OLVI_OK;
}

static OlviError skip_pad(OlviReader *r, uint32_t size) {
    if (size & 1u) return olvi_reader_skip(r, 1);
    return OLVI_OK;
}

static void set_err(OlviErrorInfo *err, OlviError code, const char *msg) {
    if (err) olvi_error_set(err, code, msg);
}

static OlviError decode_byterun1(const uint8_t *src, size_t src_size, size_t *src_pos,
                                 uint8_t *dst, size_t dst_size) {
    size_t out = 0;
    while (out < dst_size) {
        int8_t n;
        if (*src_pos >= src_size) return OLVI_ERR_TRUNCATED;
        n = (int8_t)src[*src_pos];
        (*src_pos)++;
        if (n >= 0) {
            size_t count = (size_t)n + 1u;
            if (*src_pos + count > src_size) return OLVI_ERR_TRUNCATED;
            if (out + count > dst_size) return OLVI_ERR_BAD_DATA;
            memcpy(dst + out, src + *src_pos, count);
            *src_pos += count;
            out += count;
        } else if (n != -128) {
            size_t count = (size_t)(-n) + 1u;
            uint8_t v;
            if (*src_pos >= src_size) return OLVI_ERR_TRUNCATED;
            if (out + count > dst_size) return OLVI_ERR_BAD_DATA;
            v = src[*src_pos];
            (*src_pos)++;
            memset(dst + out, v, count);
            out += count;
        }
        /* -128: no-op */
    }
    return OLVI_OK;
}

static OlviError decode_ilbm(OlviReader *r, OlviImage *img,
                             const OlviLimits *limits, OlviErrorInfo *err) {
    uint8_t hdr[12];
    uint32_t form_size = 0;
    size_t form_end;
    Bmhd bmhd;
    uint8_t *cmap = NULL;
    size_t cmap_entries = 0;
    int have_cmap = 0;
    uint8_t *body = NULL;
    size_t body_size = 0;
    int have_body = 0;
    OlviError e;

    if (!r || !img || !limits) return OLVI_ERR_INVALID_ARG;
    memset(&bmhd, 0, sizeof(bmhd));

    e = olvi_reader_read(r, hdr, 12);
    if (e != OLVI_OK) { set_err(err, e, "truncated IFF header"); return e; }
    if (memcmp(hdr, "FORM", 4) != 0) { set_err(err, OLVI_ERR_UNKNOWN_FORMAT, "not an IFF FORM"); return OLVI_ERR_UNKNOWN_FORMAT; }
    form_size = read_u32be_mem(hdr + 4);
    if (memcmp(hdr + 8, "ILBM", 4) != 0) {
        set_err(err, OLVI_ERR_UNSUPPORTED, "IFF FORM is not ILBM (PBM/ACBM not supported)");
        return OLVI_ERR_UNSUPPORTED;
    }
    form_end = 8u + (size_t)form_size;
    if (form_end > r->size) form_end = r->size; /* tolerate slightly odd sizes, reads still bounded */

    while (r->pos + 8 <= form_end) {
        uint8_t id[4];
        uint32_t csize = 0;
        int eof = 0;
        e = read_chunk_header(r, id, &csize, &eof);
        if (e != OLVI_OK) { set_err(err, e, "truncated IFF chunk header"); goto fail; }
        if (eof) break;
        if ((size_t)csize > r->size - r->pos) { set_err(err, OLVI_ERR_TRUNCATED, "IFF chunk exceeds file"); e = OLVI_ERR_TRUNCATED; goto fail; }

        if (memcmp(id, "BMHD", 4) == 0) {
            uint8_t b[20];
            if (csize < 20) { set_err(err, OLVI_ERR_BAD_HEADER, "BMHD too small"); e = OLVI_ERR_BAD_HEADER; goto fail; }
            e = olvi_reader_read(r, b, 20); if (e) { set_err(err, e, "truncated BMHD"); goto fail; }
            bmhd.w = (uint16_t)((b[0] << 8) | b[1]);
            bmhd.h = (uint16_t)((b[2] << 8) | b[3]);
            bmhd.x = (int16_t)((b[4] << 8) | b[5]);
            bmhd.y = (int16_t)((b[6] << 8) | b[7]);
            bmhd.planes = b[8];
            bmhd.masking = b[9];
            bmhd.compression = b[10];
            bmhd.pad1 = b[11];
            bmhd.transparent = (uint16_t)((b[12] << 8) | b[13]);
            bmhd.x_aspect = b[14];
            bmhd.y_aspect = b[15];
            bmhd.page_w = (int16_t)((b[16] << 8) | b[17]);
            bmhd.page_h = (int16_t)((b[18] << 8) | b[19]);
            bmhd.have = 1;
            if (csize > 20) { e = olvi_reader_skip(r, csize - 20); if (e) { set_err(err, e, "truncated BMHD"); goto fail; } }
        } else if (memcmp(id, "CMAP", 4) == 0) {
            if (cmap) { free(cmap); cmap = NULL; cmap_entries = 0; }
            cmap = (uint8_t *)malloc(csize ? csize : 1);
            if (!cmap) { set_err(err, OLVI_ERR_NOMEM, "out of memory for CMAP"); e = OLVI_ERR_NOMEM; goto fail; }
            e = olvi_reader_read(r, cmap, csize);
            if (e != OLVI_OK) { set_err(err, e, "truncated CMAP"); goto fail; }
            cmap_entries = csize / 3;
            have_cmap = 1;
        } else if (memcmp(id, "BODY", 4) == 0) {
            if (body) { free(body); body = NULL; body_size = 0; }
            body = (uint8_t *)malloc(csize ? csize : 1);
            if (!body) { set_err(err, OLVI_ERR_NOMEM, "out of memory for BODY"); e = OLVI_ERR_NOMEM; goto fail; }
            e = olvi_reader_read(r, body, csize);
            if (e != OLVI_OK) { set_err(err, e, "truncated BODY"); goto fail; }
            body_size = csize;
            have_body = 1;
        } else {
            /* skip unknown chunk */
            e = olvi_reader_skip(r, csize);
            if (e != OLVI_OK) { set_err(err, e, "truncated IFF chunk"); goto fail; }
        }
        e = skip_pad(r, csize);
        if (e != OLVI_OK) { set_err(err, e, "truncated IFF padding"); goto fail; }
    }

    if (!bmhd.have) { set_err(err, OLVI_ERR_BAD_HEADER, "missing ILBM BMHD chunk"); e = OLVI_ERR_BAD_HEADER; goto fail; }
    if (!have_body) { set_err(err, OLVI_ERR_BAD_DATA, "missing ILBM BODY chunk"); e = OLVI_ERR_BAD_DATA; goto fail; }
    if (bmhd.w == 0 || bmhd.h == 0) { set_err(err, OLVI_ERR_BAD_HEADER, "invalid ILBM dimensions"); e = OLVI_ERR_BAD_HEADER; goto fail; }
    if (bmhd.compression != 0 && bmhd.compression != 1) { set_err(err, OLVI_ERR_UNSUPPORTED, "unsupported ILBM compression"); e = OLVI_ERR_UNSUPPORTED; goto fail; }
    if (bmhd.planes == 0 || bmhd.planes > 32) { set_err(err, OLVI_ERR_UNSUPPORTED, "unsupported ILBM plane count"); e = OLVI_ERR_UNSUPPORTED; goto fail; }

    /* Determine mode */
    {
        int ham = 0;
        int ehb = 0;
        (void)ham; (void)ehb;
        /* We don't parse CAMG here; treat >8 planes as 24-bit only when 24/25. */
        if (bmhd.planes == 24 || bmhd.planes == 25) {
            /* deep/truecolor planar */
        } else if (bmhd.planes > 8) {
            set_err(err, OLVI_ERR_UNSUPPORTED, "HAM/extra-plane ILBM modes not supported yet");
            e = OLVI_ERR_UNSUPPORTED; goto fail;
        }
    }

    if (olvi_limits_check_image(limits, bmhd.w, bmhd.h, 4) != 0) {
        set_err(err, OLVI_ERR_LIMIT, "ILBM image exceeds safety limits");
        e = OLVI_ERR_LIMIT; goto fail;
    }

    e = olvi_image_alloc(img, bmhd.w, bmhd.h, OLVI_PIX_RGBA8, limits);
    if (e != OLVI_OK) { set_err(err, e, "failed to allocate image"); goto fail; }

    {
        uint32_t row_bytes = ((uint32_t)bmhd.w + 15u) / 16u * 2u; /* words */
        size_t planes_per_row = bmhd.planes;
        size_t mask_plane = (bmhd.masking == 1) ? 1u : 0u;
        size_t total_planes = planes_per_row + mask_plane;
        size_t row_plane_bytes;
        size_t src_pos = 0;
        uint32_t y;
        uint8_t *plane_buf = NULL;

        if (!olvi_mul_size(row_bytes, total_planes, &row_plane_bytes)) {
            set_err(err, OLVI_ERR_LIMIT, "ILBM row size overflow"); e = OLVI_ERR_LIMIT; goto fail;
        }
        plane_buf = (uint8_t *)malloc(row_plane_bytes ? row_plane_bytes : 1);
        if (!plane_buf) { set_err(err, OLVI_ERR_NOMEM, "out of memory decoding ILBM"); e = OLVI_ERR_NOMEM; goto fail; }

        for (y = 0; y < bmhd.h; y++) {
            size_t p;
            /* read/decompress planes for this row */
            for (p = 0; p < total_planes; p++) {
                uint8_t *dst = plane_buf + p * row_bytes;
                if (bmhd.compression == 0) {
                    if (src_pos + row_bytes > body_size) { free(plane_buf); set_err(err, OLVI_ERR_TRUNCATED, "truncated ILBM body"); e = OLVI_ERR_TRUNCATED; goto fail; }
                    memcpy(dst, body + src_pos, row_bytes);
                    src_pos += row_bytes;
                } else {
                    e = decode_byterun1(body, body_size, &src_pos, dst, row_bytes);
                    if (e != OLVI_OK) { free(plane_buf); set_err(err, e, "invalid ILBM ByteRun1 data"); goto fail; }
                }
            }

            /* compose pixels */
            {
                uint32_t x;
                for (x = 0; x < bmhd.w; x++) {
                    uint32_t byte_index = x / 8u;
                    uint8_t bit = (uint8_t)(7u - (x % 8u));
                    uint8_t *dst = img->pixels + (size_t)y * img->stride + (size_t)x * 4u;
                    if (bmhd.planes <= 8) {
                        unsigned int idx = 0;
                        size_t pp;
                        for (pp = 0; pp < bmhd.planes; pp++) {
                            uint8_t v = plane_buf[pp * row_bytes + byte_index];
                            if (v & (1u << bit)) idx |= (1u << pp);
                        }
                        if (have_cmap && (size_t)idx < cmap_entries) {
                            dst[0] = cmap[idx * 3 + 0];
                            dst[1] = cmap[idx * 3 + 1];
                            dst[2] = cmap[idx * 3 + 2];
                        } else if (have_cmap && cmap_entries > 0) {
                            /* out of range - clamp to last */
                            size_t li = cmap_entries - 1;
                            dst[0] = cmap[li * 3 + 0]; dst[1] = cmap[li * 3 + 1]; dst[2] = cmap[li * 3 + 2];
                        } else {
                            /* grayscale fallback */
                            uint8_t g = (bmhd.planes >= 8) ? (uint8_t)idx : (uint8_t)(idx * 255u / ((1u << bmhd.planes) - 1u));
                            dst[0] = g; dst[1] = g; dst[2] = g;
                        }
                        dst[3] = 255;
                        if (bmhd.masking == 2 && idx == bmhd.transparent) dst[3] = 0;
                        if (bmhd.masking == 1) {
                            uint8_t mv = plane_buf[bmhd.planes * row_bytes + byte_index];
                            dst[3] = (mv & (1u << bit)) ? 255 : 0;
                        }
                    } else {
                        /* 24-bit: planes 0-7 R, 8-15 G, 16-23 B, optional 24 alpha */
                        uint8_t rv=0, gv=0, bv=0, av=255;
                        size_t pp;
                        for (pp = 0; pp < 8; pp++) {
                            uint8_t v = plane_buf[(pp + 0) * row_bytes + byte_index];
                            if (v & (1u << bit)) rv |= (uint8_t)(1u << pp);
                        }
                        for (pp = 0; pp < 8; pp++) {
                            uint8_t v = plane_buf[(pp + 8) * row_bytes + byte_index];
                            if (v & (1u << bit)) gv |= (uint8_t)(1u << pp);
                        }
                        for (pp = 0; pp < 8; pp++) {
                            uint8_t v = plane_buf[(pp + 16) * row_bytes + byte_index];
                            if (v & (1u << bit)) bv |= (uint8_t)(1u << pp);
                        }
                        if (bmhd.planes >= 25) {
                            av = 0;
                            for (pp = 0; pp < 8; pp++) {
                                uint8_t v = plane_buf[(pp + 24) * row_bytes + byte_index];
                                if (v & (1u << bit)) av |= (uint8_t)(1u << pp);
                            }
                        }
                        dst[0]=rv; dst[1]=gv; dst[2]=bv; dst[3]=av;
                    }
                }
            }
        }
        free(plane_buf);
    }

    free(cmap);
    free(body);
    return OLVI_OK;

fail:
    if (cmap) free(cmap);
    if (body) free(body);
    olvi_image_free(img);
    if (err && err->code == OLVI_OK) olvi_error_set(err, e ? e : OLVI_ERR_BAD_DATA, "ILBM decode failed");
    return e ? e : OLVI_ERR_BAD_DATA;
}

const OlviFormat olvi_format_ilbm = {
    "ilbm",
    "IFF / ILBM",
    "iff,ilbm,lbm",
    probe_ilbm,
    decode_ilbm
};
