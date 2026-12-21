#include "olvi/format.h"
#include "olvi/limits.h"
#include <string.h>
#include <stdlib.h>

/*
 * Truevision TGA (TARGA) decoder - v1.
 *
 * Supported:
 *  - image types 1/2/3 (uncompressed color-mapped/truecolor/grayscale)
 *  - image types 9/10/11 (RLE color-mapped/truecolor/grayscale)
 *  - 8/15/16/24/32-bit pixels; 8/15/16/24/32-bit color-map entries
 *  - origin bits (top/bottom, left/right)
 *  - attribute bits treated as alpha for 32-bit (and 16-bit when 1 bit)
 *
 * Not supported (clear error): interleaved images, unusual field layouts.
 *
 * TGA has weak identification; probe is conservative and requires structure
 * to make sense. Footer signature "TRUEVISION-XFILE." is accepted when present
 * but not required.
 */

typedef struct TgaHeader {
    uint8_t id_len;
    uint8_t cmap_type;
    uint8_t img_type;
    uint16_t cmap_first;
    uint16_t cmap_len;
    uint8_t cmap_depth;
    uint16_t x_origin;
    uint16_t y_origin;
    uint16_t width;
    uint16_t height;
    uint8_t pixel_depth;
    uint8_t descriptor;
} TgaHeader;

static OlviError read_header(OlviReader *r, TgaHeader *h, OlviErrorInfo *err) {
    OlviError e;
    (void)err;
    memset(h, 0, sizeof(*h));
    e = olvi_reader_read_u8(r, &h->id_len); if (e) return e;
    e = olvi_reader_read_u8(r, &h->cmap_type); if (e) return e;
    e = olvi_reader_read_u8(r, &h->img_type); if (e) return e;
    e = olvi_reader_read_u16le(r, &h->cmap_first); if (e) return e;
    e = olvi_reader_read_u16le(r, &h->cmap_len); if (e) return e;
    e = olvi_reader_read_u8(r, &h->cmap_depth); if (e) return e;
    e = olvi_reader_read_u16le(r, &h->x_origin); if (e) return e;
    e = olvi_reader_read_u16le(r, &h->y_origin); if (e) return e;
    e = olvi_reader_read_u16le(r, &h->width); if (e) return e;
    e = olvi_reader_read_u16le(r, &h->height); if (e) return e;
    e = olvi_reader_read_u8(r, &h->pixel_depth); if (e) return e;
    e = olvi_reader_read_u8(r, &h->descriptor); if (e) return e;
    return OLVI_OK;
}

static int valid_img_type(uint8_t t) {
    return t == 1 || t == 2 || t == 3 || t == 9 || t == 10 || t == 11;
}
static int is_rle(uint8_t t) { return t >= 9; }
static int is_color_mapped(uint8_t t) { return t == 1 || t == 9; }
static int is_truecolor(uint8_t t) { return t == 2 || t == 10; }
static int is_grayscale(uint8_t t) { return t == 3 || t == 11; }

static int valid_pixel_depth(uint8_t t, uint8_t d) {
    if (is_color_mapped(t)) return d == 8 || d == 15 || d == 16;
    if (is_truecolor(t)) return d == 15 || d == 16 || d == 24 || d == 32;
    if (is_grayscale(t)) return d == 8 || d == 16;
    return 0;
}
static int valid_cmap_depth(uint8_t d) {
    return d == 15 || d == 16 || d == 24 || d == 32;
}

static OlviError validate_header(const TgaHeader *h, size_t file_size, OlviErrorInfo *err) {
    uint8_t attr = h->descriptor & 0x0Fu;
    uint8_t interleave = (h->descriptor >> 6) & 0x03u;
    (void)file_size;
    if (!valid_img_type(h->img_type)) {
        olvi_error_set(err, OLVI_ERR_BAD_HEADER, "unsupported TGA image type");
        return OLVI_ERR_BAD_HEADER;
    }
    if (h->width == 0 || h->height == 0) {
        olvi_error_set(err, OLVI_ERR_BAD_HEADER, "invalid TGA dimensions");
        return OLVI_ERR_BAD_HEADER;
    }
    if (!valid_pixel_depth(h->img_type, h->pixel_depth)) {
        olvi_error_set(err, OLVI_ERR_BAD_HEADER, "unsupported TGA pixel depth");
        return OLVI_ERR_BAD_HEADER;
    }
    if (is_color_mapped(h->img_type)) {
        if (h->cmap_type != 1 || h->cmap_len == 0 || !valid_cmap_depth(h->cmap_depth)) {
            olvi_error_set(err, OLVI_ERR_BAD_HEADER, "invalid TGA color map");
            return OLVI_ERR_BAD_HEADER;
        }
    } else {
        if (h->cmap_type != 0 && h->cmap_type != 1) {
            olvi_error_set(err, OLVI_ERR_BAD_HEADER, "invalid TGA color map type");
            return OLVI_ERR_BAD_HEADER;
        }
    }
    if (interleave != 0) {
        olvi_error_set(err, OLVI_ERR_UNSUPPORTED, "interleaved TGA not supported");
        return OLVI_ERR_UNSUPPORTED;
    }
    if (attr > 8) {
        olvi_error_set(err, OLVI_ERR_BAD_HEADER, "invalid TGA attribute bits");
        return OLVI_ERR_BAD_HEADER;
    }
    /* 16-bit grayscale would mean 8 gray + 8 alpha; rare but handle as unsupported for now */
    if (is_grayscale(h->img_type) && h->pixel_depth == 16) {
        olvi_error_set(err, OLVI_ERR_UNSUPPORTED, "16-bit grayscale TGA not supported");
        return OLVI_ERR_UNSUPPORTED;
    }
    return OLVI_OK;
}

static OlviError probe_tga(OlviReader *r, int *confidence, OlviErrorInfo *err) {
    TgaHeader h;
    OlviError e;
    size_t n;
    uint8_t tail[18];
    int score = 0;
    if (!r || !confidence) return OLVI_ERR_INVALID_ARG;
    *confidence = 0;
    if (r->size < 18) return OLVI_ERR_UNKNOWN_FORMAT;
    e = read_header(r, &h, err);
    if (e != OLVI_OK) { olvi_error_clear(err); return OLVI_ERR_UNKNOWN_FORMAT; }

    if (!valid_img_type(h.img_type)) return OLVI_ERR_UNKNOWN_FORMAT;
    if (h.width == 0 || h.height == 0) return OLVI_ERR_UNKNOWN_FORMAT;
    if (!valid_pixel_depth(h.img_type, h.pixel_depth)) return OLVI_ERR_UNKNOWN_FORMAT;
    if ((h.descriptor & 0xC0u) != 0) return OLVI_ERR_UNKNOWN_FORMAT; /* interleave */
    if (is_color_mapped(h.img_type)) {
        if (h.cmap_type != 1 || h.cmap_len == 0 || !valid_cmap_depth(h.cmap_depth)) return OLVI_ERR_UNKNOWN_FORMAT;
    } else {
        if (h.cmap_type > 1) return OLVI_ERR_UNKNOWN_FORMAT;
    }

    /* Footer signature is strong evidence when present. */
    if (r->size >= 26) {
        OlviReader tailr = *r;
        tailr.pos = r->size - 18;
        if (olvi_reader_read(&tailr, tail, 18) == OLVI_OK) {
            if (memcmp(tail, "TRUEVISION-XFILE.", 17) == 0) score += 70;
        }
    }

    /* Extension area / known v2 signature patterns not required. Use structure score. */
    score += 10; /* valid header */
    if (h.id_len == 0) score += 2;
    if (h.x_origin == 0 && h.y_origin == 0) score += 2;
    if (h.cmap_type == (is_color_mapped(h.img_type) ? 1 : h.cmap_type)) score += 1;

    /* avoid claiming random files: require some signal beyond bare validity */
    if (score < 15) return OLVI_ERR_UNKNOWN_FORMAT;
    /* Also require file to be large enough for id + cmap + at least some pixel data */
    {
        size_t cmap_bytes = 0;
        size_t min_pixels = 0;
        size_t need = 18 + (size_t)h.id_len;
        if (h.cmap_type == 1) {
            size_t entry = (h.cmap_depth + 7u) / 8u;
            if (!olvi_mul_size((size_t)h.cmap_len, entry, &cmap_bytes)) return OLVI_ERR_UNKNOWN_FORMAT;
            if (!olvi_add_size(need, cmap_bytes, &need)) return OLVI_ERR_UNKNOWN_FORMAT;
        }
        min_pixels = (size_t)((h.pixel_depth + 7u) / 8u); /* at least 1 pixel */
        if (!olvi_add_size(need, min_pixels, &need)) return OLVI_ERR_UNKNOWN_FORMAT;
        if (r->size < need) return OLVI_ERR_UNKNOWN_FORMAT;
    }

    /* Cap to 100 */
    if (score > 100) score = 100;
    /* Weak structural match: be modest unless footer was present */
    if (score < 70 && score > 55) score = 55;
    *confidence = score;
    (void)n;
    return OLVI_OK;
}

static void decode_pixel_to_rgba(const uint8_t *p, uint8_t depth, uint8_t attr_bits,
                                 uint8_t *dst) {
    if (depth == 32) {
        dst[0] = p[2]; dst[1] = p[1]; dst[2] = p[0];
        dst[3] = (attr_bits == 8 || attr_bits == 0) ? p[3] : 255;
        /* when attr_bits==0 many files still store useful alpha; keep it */
    } else if (depth == 24) {
        dst[0] = p[2]; dst[1] = p[1]; dst[2] = p[0]; dst[3] = 255;
    } else if (depth == 16 || depth == 15) {
        uint16_t v = (uint16_t)p[0] | ((uint16_t)p[1] << 8);
        uint8_t r5 = (uint8_t)((v >> 10) & 0x1f);
        uint8_t g5 = (uint8_t)((v >> 5) & 0x1f);
        uint8_t b5 = (uint8_t)(v & 0x1f);
        dst[0] = (uint8_t)((r5 << 3) | (r5 >> 2));
        dst[1] = (uint8_t)((g5 << 3) | (g5 >> 2));
        dst[2] = (uint8_t)((b5 << 3) | (b5 >> 2));
        if (depth == 16 && attr_bits == 1) dst[3] = (v & 0x8000u) ? 255 : 0;
        else dst[3] = 255;
    } else { /* 8-bit grayscale or index treated as gray by caller only for gray */
        dst[0] = p[0]; dst[1] = p[0]; dst[2] = p[0]; dst[3] = 255;
    }
}

static OlviError read_pixel_raw(OlviReader *r, uint8_t *buf, size_t nbytes) {
    return olvi_reader_read(r, buf, nbytes);
}

typedef struct TgaPixelSrc {
    OlviReader *r;
    int rle;
    size_t pixel_bytes;
    size_t pixels_left; /* total pixels remaining */
    /* RLE state */
    int packet_count;   /* remaining pixels in current packet */
    int packet_repeat;  /* 1 = RLE packet, 0 = raw packet */
    uint8_t packet_pixel[4];
} TgaPixelSrc;

static OlviError next_pixel(TgaPixelSrc *s, uint8_t *out) {
    OlviError e;
    if (s->pixels_left == 0) return OLVI_ERR_BAD_DATA;
    if (!s->rle) {
        e = read_pixel_raw(s->r, out, s->pixel_bytes);
        if (e) return e;
        s->pixels_left--;
        return OLVI_OK;
    }
    if (s->packet_count == 0) {
        uint8_t hdr = 0;
        e = olvi_reader_read_u8(s->r, &hdr);
        if (e) return e;
        s->packet_repeat = (hdr & 0x80u) ? 1 : 0;
        s->packet_count = (int)(hdr & 0x7Fu) + 1;
        if ((size_t)s->packet_count > s->pixels_left) return OLVI_ERR_BAD_DATA;
        if (s->packet_repeat) {
            e = read_pixel_raw(s->r, s->packet_pixel, s->pixel_bytes);
            if (e) return e;
        }
    }
    if (s->packet_repeat) {
        memcpy(out, s->packet_pixel, s->pixel_bytes);
    } else {
        e = read_pixel_raw(s->r, out, s->pixel_bytes);
        if (e) return e;
    }
    s->packet_count--;
    s->pixels_left--;
    return OLVI_OK;
}

static OlviError decode_tga(OlviReader *r, OlviImage *img,
                            const OlviLimits *limits, OlviErrorInfo *err) {
    TgaHeader h;
    OlviError e;
    size_t cmap_bytes = 0;
    size_t pixel_bytes = 0;
    uint8_t *cmap = NULL;
    size_t cmap_entry_bytes = 0;
    size_t total_pixels = 0;
    TgaPixelSrc src;
    uint32_t y;
    uint8_t pxbuf[4];
    int top_origin;
    int right_origin;
    uint8_t attr_bits;

    if (!r || !img || !limits) return OLVI_ERR_INVALID_ARG;
    e = read_header(r, &h, err);
    if (e != OLVI_OK) { if (err && err->code == OLVI_OK) olvi_error_set(err, e, "truncated TGA header"); return e; }
    e = validate_header(&h, r->size, err);
    if (e != OLVI_OK) return e;

    attr_bits = h.descriptor & 0x0Fu;
    top_origin = (h.descriptor & 0x20u) ? 1 : 0;
    right_origin = (h.descriptor & 0x10u) ? 1 : 0;

    /* Skip image ID */
    if (h.id_len > 0) {
        e = olvi_reader_skip(r, h.id_len);
        if (e != OLVI_OK) { olvi_error_set(err, e, "truncated TGA image id"); return e; }
    }

    /* Read color map if present */
    if (h.cmap_type == 1) {
        cmap_entry_bytes = (h.cmap_depth + 7u) / 8u;
        if (!olvi_mul_size((size_t)h.cmap_len, cmap_entry_bytes, &cmap_bytes)) {
            olvi_error_set(err, OLVI_ERR_BAD_DATA, "TGA color map size overflow");
            return OLVI_ERR_BAD_DATA;
        }
        cmap = (uint8_t *)malloc(cmap_bytes);
        if (!cmap) { olvi_error_set(err, OLVI_ERR_NOMEM, "out of memory reading TGA color map"); return OLVI_ERR_NOMEM; }
        e = olvi_reader_read(r, cmap, cmap_bytes);
        if (e != OLVI_OK) {
            free(cmap);
            olvi_error_set(err, e, "truncated TGA color map");
            return e;
        }
    }

    pixel_bytes = (h.pixel_depth + 7u) / 8u;
    if (pixel_bytes == 0 || pixel_bytes > 4) {
        free(cmap);
        olvi_error_set(err, OLVI_ERR_BAD_HEADER, "invalid TGA pixel size");
        return OLVI_ERR_BAD_HEADER;
    }

    if (olvi_limits_check_image(limits, h.width, h.height, 4) != 0) {
        free(cmap);
        olvi_error_set(err, OLVI_ERR_LIMIT, "TGA image exceeds safety limits");
        return OLVI_ERR_LIMIT;
    }

    e = olvi_image_alloc(img, h.width, h.height, OLVI_PIX_RGBA8, limits);
    if (e != OLVI_OK) {
        free(cmap);
        olvi_error_set(err, e, "failed to allocate image");
        return e;
    }

    if (!olvi_mul_size((size_t)h.width, (size_t)h.height, &total_pixels)) {
        free(cmap);
        olvi_image_free(img);
        olvi_error_set(err, OLVI_ERR_LIMIT, "TGA pixel count overflow");
        return OLVI_ERR_LIMIT;
    }

    memset(&src, 0, sizeof(src));
    src.r = r;
    src.rle = is_rle(h.img_type);
    src.pixel_bytes = pixel_bytes;
    src.pixels_left = total_pixels;

    for (y = 0; y < h.height; y++) {
        uint32_t row = top_origin ? y : (uint32_t)(h.height - 1u - y);
        uint32_t x;
        for (x = 0; x < h.width; x++) {
            uint32_t col = right_origin ? (uint32_t)(h.width - 1u - x) : x;
            uint8_t *dst = img->pixels + (size_t)row * img->stride + (size_t)col * 4u;
            e = next_pixel(&src, pxbuf);
            if (e != OLVI_OK) {
                free(cmap);
                olvi_image_free(img);
                olvi_error_set(err, e == OLVI_ERR_BAD_DATA ? OLVI_ERR_BAD_DATA : e,
                               "truncated/invalid TGA pixel data");
                return (e == OLVI_ERR_BAD_DATA) ? OLVI_ERR_BAD_DATA : e;
            }

            if (is_truecolor(h.img_type)) {
                decode_pixel_to_rgba(pxbuf, h.pixel_depth, attr_bits, dst);
            } else if (is_grayscale(h.img_type)) {
                dst[0] = pxbuf[0]; dst[1] = pxbuf[0]; dst[2] = pxbuf[0]; dst[3] = 255;
            } else {
                /* color-mapped */
                uint32_t idx = 0;
                uint32_t entry_index;
                const uint8_t *ep;
                if (h.pixel_depth == 8) idx = pxbuf[0];
                else if (h.pixel_depth == 16 || h.pixel_depth == 15) idx = (uint32_t)pxbuf[0] | ((uint32_t)pxbuf[1] << 8);
                else { idx = pxbuf[0]; }
                if (idx < h.cmap_first) {
                    free(cmap); olvi_image_free(img);
                    olvi_error_set(err, OLVI_ERR_BAD_DATA, "TGA color map index out of range");
                    return OLVI_ERR_BAD_DATA;
                }
                entry_index = idx - h.cmap_first;
                if (entry_index >= h.cmap_len) {
                    free(cmap); olvi_image_free(img);
                    olvi_error_set(err, OLVI_ERR_BAD_DATA, "TGA color map index out of range");
                    return OLVI_ERR_BAD_DATA;
                }
                ep = cmap + (size_t)entry_index * cmap_entry_bytes;
                decode_pixel_to_rgba(ep, h.cmap_depth, (h.cmap_depth == 32) ? 8 : 0, dst);
            }
        }
    }

    free(cmap);
    return OLVI_OK;
}

const OlviFormat olvi_format_tga = {
    "tga",
    "Truevision TGA",
    "tga,targa",
    probe_tga,
    decode_tga
};
