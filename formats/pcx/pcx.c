#include "olvi/format.h"
#include <string.h>
#include <stdlib.h>

/*
 * PCX (ZSoft Paintbrush) decoder.
 * Supports common PCX files:
 * - version 0,2,3,5 (common)
 * - encoding 1 (RLE)
 * - 1/2/4/8 bits per plane, 1/3/4 planes
 * - 8-bit single-plane (grayscale or palette) with optional 256-color VGA palette
 * - 1-bit/4-plane and 1-bit/1-plane
 *
 * Unsupported variants fail with a clear error.
 */

typedef struct PcxHeader {
    uint8_t manufacturer; /* 10 */
    uint8_t version;
    uint8_t encoding;
    uint8_t bits_per_plane;
    uint16_t xmin, ymin, xmax, ymax;
    uint16_t hdpi, vdpi;
    uint8_t colormap[48];
    uint8_t reserved;
    uint8_t nplanes;
    uint16_t bytes_per_line;
    uint16_t palette_info;
    uint16_t hscreen, vscreen;
    uint8_t filler[54];
} PcxHeader;

static OlviError pcx_read_header(OlviReader *r, PcxHeader *h) {
    OlviError e;
    uint8_t raw[128];
    e = olvi_reader_read(r, raw, 128);
    if (e != OLVI_OK) return e;
    h->manufacturer = raw[0];
    h->version = raw[1];
    h->encoding = raw[2];
    h->bits_per_plane = raw[3];
    h->xmin = (uint16_t)(raw[4] | ((uint16_t)raw[5] << 8));
    h->ymin = (uint16_t)(raw[6] | ((uint16_t)raw[7] << 8));
    h->xmax = (uint16_t)(raw[8] | ((uint16_t)raw[9] << 8));
    h->ymax = (uint16_t)(raw[10] | ((uint16_t)raw[11] << 8));
    h->hdpi = (uint16_t)(raw[12] | ((uint16_t)raw[13] << 8));
    h->vdpi = (uint16_t)(raw[14] | ((uint16_t)raw[15] << 8));
    memcpy(h->colormap, raw + 16, 48);
    h->reserved = raw[64];
    h->nplanes = raw[65];
    h->bytes_per_line = (uint16_t)(raw[66] | ((uint16_t)raw[67] << 8));
    h->palette_info = (uint16_t)(raw[68] | ((uint16_t)raw[69] << 8));
    h->hscreen = (uint16_t)(raw[70] | ((uint16_t)raw[71] << 8));
    h->vscreen = (uint16_t)(raw[72] | ((uint16_t)raw[73] << 8));
    memcpy(h->filler, raw + 74, 54);
    return OLVI_OK;
}

static int pcx_header_looks_valid(const PcxHeader *h) {
    if (h->manufacturer != 0x0A) return 0;
    if (h->encoding != 0 && h->encoding != 1) return 0;
    if (h->bits_per_plane != 1 && h->bits_per_plane != 2 && h->bits_per_plane != 4 && h->bits_per_plane != 8) return 0;
    if (h->nplanes != 1 && h->nplanes != 3 && h->nplanes != 4) return 0;
    if (h->xmax < h->xmin || h->ymax < h->ymin) return 0;
    if (h->bytes_per_line == 0) return 0;
    return 1;
}

static OlviError pcx_probe(OlviReader *r, int *confidence, OlviErrorInfo *err) {
    PcxHeader h;
    OlviError e;
    (void)err;
    if (confidence) *confidence = 0;
    e = pcx_read_header(r, &h);
    if (e != OLVI_OK) return OLVI_ERR_UNKNOWN_FORMAT;
    if (h.manufacturer != 0x0A) return OLVI_ERR_UNKNOWN_FORMAT;
    if (!pcx_header_looks_valid(&h)) return OLVI_ERR_UNKNOWN_FORMAT;
    if (confidence) *confidence = 90;
    return OLVI_OK;
}

/* Read one RLE-decoded byte (PCX encoding 1). */
static OlviError pcx_read_rle(OlviReader *r, uint8_t *out) {
    uint8_t b;
    OlviError e = olvi_reader_read_u8(r, &b);
    if (e != OLVI_OK) return e;
    if ((b & 0xC0) == 0xC0) {
        uint8_t count = (uint8_t)(b & 0x3F);
        uint8_t val;
        if (count == 0) return OLVI_ERR_BAD_DATA;
        e = olvi_reader_read_u8(r, &val);
        if (e != OLVI_OK) return e;
        /* We return count/value via a small static state? No - better decode scanline-wise. */
        /* This function is not used; keep for clarity. */
        *out = val;
        return OLVI_OK;
    }
    *out = b;
    return OLVI_OK;
}

/* Decode one scanline plane (bytes_per_line bytes) into dst. */
static OlviError pcx_decode_plane(OlviReader *r, uint8_t *dst, uint16_t bytes_per_line, int encoded) {
    uint16_t i = 0;
    while (i < bytes_per_line) {
        uint8_t b;
        OlviError e = olvi_reader_read_u8(r, &b);
        if (e != OLVI_OK) return e;
        if (encoded && (b & 0xC0) == 0xC0) {
            uint8_t count = (uint8_t)(b & 0x3F);
            uint8_t val;
            if (count == 0) return OLVI_ERR_BAD_DATA;
            e = olvi_reader_read_u8(r, &val);
            if (e != OLVI_OK) return e;
            while (count-- > 0) {
                if (i >= bytes_per_line) return OLVI_ERR_BAD_DATA;
                dst[i++] = val;
            }
        } else {
            dst[i++] = b;
        }
    }
    return OLVI_OK;
}

static void pcx_set_rgb(uint8_t *dst, size_t idx, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    dst[idx*4+0] = r; dst[idx*4+1] = g; dst[idx*4+2] = b; dst[idx*4+3] = a;
}

static OlviError pcx_decode(OlviReader *r, OlviImage *img,
                            const OlviLimits *limits, OlviErrorInfo *err) {
    PcxHeader h;
    OlviError e;
    uint32_t width, height;
    size_t scanline_bytes;
    uint8_t *planes_buf = NULL;
    uint32_t y;
    int encoded;
    uint8_t vga_palette[768];
    int has_vga_palette = 0;

    e = pcx_read_header(r, &h);
    if (e != OLVI_OK) { olvi_error_set(err, e, "could not read PCX header"); return e; }
    if (!pcx_header_looks_valid(&h)) { olvi_error_set(err, OLVI_ERR_BAD_HEADER, "not a valid PCX header"); return OLVI_ERR_BAD_HEADER; }
    if (h.encoding != 0 && h.encoding != 1) { olvi_error_set(err, OLVI_ERR_UNSUPPORTED, "unknown PCX encoding"); return OLVI_ERR_UNSUPPORTED; }
    encoded = (h.encoding == 1);

    width = (uint32_t)h.xmax - (uint32_t)h.xmin + 1u;
    height = (uint32_t)h.ymax - (uint32_t)h.ymin + 1u;
    if (width == 0 || height == 0) { olvi_error_set(err, OLVI_ERR_BAD_HEADER, "invalid PCX dimensions"); return OLVI_ERR_BAD_HEADER; }

    /* bounds: bytes_per_line must be >= width*bits/8 rounded up per plane */
    {
        uint32_t min_bpl = (((uint32_t)width * (uint32_t)h.bits_per_plane) + 7u) / 8u;
        if (h.bytes_per_line < min_bpl) { olvi_error_set(err, OLVI_ERR_BAD_HEADER, "PCX bytes_per_line is too small"); return OLVI_ERR_BAD_HEADER; }
    }

    /* total scanline buffer for all planes */
    if (!olvi_mul_size((size_t)h.bytes_per_line, (size_t)h.nplanes, &scanline_bytes)) {
        olvi_error_set(err, OLVI_ERR_LIMIT, "PCX scanline size overflow"); return OLVI_ERR_LIMIT;
    }
    /* also guard overall allocation */
    if (scanline_bytes > (size_t)16 * 1024 * 1024) { olvi_error_set(err, OLVI_ERR_LIMIT, "PCX scanline too large"); return OLVI_ERR_LIMIT; }

    planes_buf = (uint8_t *)malloc(scanline_bytes);
    if (!planes_buf) { olvi_error_set(err, OLVI_ERR_NOMEM, NULL); return OLVI_ERR_NOMEM; }

    /* We decode to RGBA8 for simplicity and correctness. */
    e = olvi_image_alloc(img, width, height, OLVI_PIX_RGBA8, limits);
    if (e != OLVI_OK) { free(planes_buf); olvi_error_set(err, e, "image dimensions exceed limits"); return e; }

    /* For 8-bit single-plane images, there may be a 256-color VGA palette
     * at end of file: marker 0x0C followed by 768 bytes. Read it now if present
     * by seeking to end-769. We need to preserve current position. */
    if (h.bits_per_plane == 8 && h.nplanes == 1 && r->size >= 769) {
        size_t pal_pos = r->size - 769;
        uint8_t marker = r->data[pal_pos];
        if (marker == 0x0C) {
            memcpy(vga_palette, r->data + pal_pos + 1, 768);
            has_vga_palette = 1;
        }
    }

    /* Decode pixel data scanlines */
    for (y = 0; y < height; y++) {
        uint16_t p;
        for (p = 0; p < h.nplanes; p++) {
            e = pcx_decode_plane(r, planes_buf + (size_t)p * (size_t)h.bytes_per_line, h.bytes_per_line, encoded);
            if (e != OLVI_OK) { free(planes_buf); olvi_image_free(img); olvi_error_set(err, e, "corrupt PCX RLE data"); return e; }
        }

        /* expand planes to RGBA */
        if (h.bits_per_plane == 8 && h.nplanes == 3) {
            uint32_t x;
            for (x = 0; x < width; x++) {
                uint8_t rr = planes_buf[(size_t)0 * h.bytes_per_line + x];
                uint8_t gg = planes_buf[(size_t)1 * h.bytes_per_line + x];
                uint8_t bb = planes_buf[(size_t)2 * h.bytes_per_line + x];
                pcx_set_rgb(img->pixels, (size_t)y * width + x, rr, gg, bb, 255);
            }
        } else if (h.bits_per_plane == 8 && h.nplanes == 1) {
            uint32_t x;
            for (x = 0; x < width; x++) {
                uint8_t idx = planes_buf[x];
                if (has_vga_palette) {
                    pcx_set_rgb(img->pixels, (size_t)y * width + x,
                        vga_palette[(size_t)idx*3+0], vga_palette[(size_t)idx*3+1], vga_palette[(size_t)idx*3+2], 255);
                } else {
                    /* grayscale / no palette */
                    pcx_set_rgb(img->pixels, (size_t)y * width + x, idx, idx, idx, 255);
                }
            }
        } else if (h.bits_per_plane == 1 && h.nplanes == 1) {
            /* 1-bit monochrome */
            uint32_t x;
            for (x = 0; x < width; x++) {
                uint8_t byte = planes_buf[x / 8];
                uint8_t bit = (uint8_t)((byte >> (7 - (x % 8))) & 1u);
                uint8_t v = bit ? 255 : 0;
                /* Some PCX use palette[0..5] for B/W; prefer bit meaning */
                (void)v;
                if (h.colormap[0] == 0 && h.colormap[1] == 0 && h.colormap[2] == 0 && h.colormap[3] == 255) {
                    /* common B/W palette */
                    uint8_t *c = &h.colormap[bit ? 3 : 0];
                    pcx_set_rgb(img->pixels, (size_t)y * width + x, c[0], c[1], c[2], 255);
                } else {
                    pcx_set_rgb(img->pixels, (size_t)y * width + x, bit ? 255 : 0, bit ? 255 : 0, bit ? 255 : 0, 255);
                }
            }
        } else if (h.bits_per_plane == 1 && h.nplanes == 4) {
            /* 16-color planar (EGA/VGA 16). */
            uint32_t x;
            for (x = 0; x < width; x++) {
                int bit = 7 - (int)(x % 8);
                size_t byte_index = x / 8;
                uint8_t idx = 0;
                uint16_t plane;
                for (plane = 0; plane < 4; plane++) {
                    uint8_t b = planes_buf[(size_t)plane * h.bytes_per_line + byte_index];
                    if ((b >> bit) & 1u) idx |= (uint8_t)(1u << plane);
                }
                /* use header colormap (16 colors * 3 bytes = 48 bytes) */
                {
                    uint8_t rr = h.colormap[(size_t)idx * 3 + 0];
                    uint8_t gg = h.colormap[(size_t)idx * 3 + 1];
                    uint8_t bb = h.colormap[(size_t)idx * 3 + 2];
                    pcx_set_rgb(img->pixels, (size_t)y * width + x, rr, gg, bb, 255);
                }
            }
        } else if (h.bits_per_plane == 1 && h.nplanes == 3) {
            /* 3-plane 1-bit (8 colors) */
            uint32_t x;
            for (x = 0; x < width; x++) {
                int bit = 7 - (int)(x % 8);
                size_t byte_index = x / 8;
                uint8_t idx = 0;
                uint16_t plane;
                for (plane = 0; plane < 3; plane++) {
                    uint8_t b = planes_buf[(size_t)plane * h.bytes_per_line + byte_index];
                    if ((b >> bit) & 1u) idx |= (uint8_t)(1u << plane);
                }
                {
                    uint8_t rr = h.colormap[(size_t)idx * 3 + 0];
                    uint8_t gg = h.colormap[(size_t)idx * 3 + 1];
                    uint8_t bb = h.colormap[(size_t)idx * 3 + 2];
                    pcx_set_rgb(img->pixels, (size_t)y * width + x, rr, gg, bb, 255);
                }
            }
        } else if (h.bits_per_plane == 4 && h.nplanes == 1) {
            /* 4-bit single plane, 16 colors from header */
            uint32_t x;
            for (x = 0; x < width; x++) {
                uint8_t byte = planes_buf[x / 2];
                uint8_t idx = (x % 2 == 0) ? (uint8_t)((byte >> 4) & 0x0Fu) : (uint8_t)(byte & 0x0Fu);
                uint8_t rr = h.colormap[(size_t)idx * 3 + 0];
                uint8_t gg = h.colormap[(size_t)idx * 3 + 1];
                uint8_t bb = h.colormap[(size_t)idx * 3 + 2];
                pcx_set_rgb(img->pixels, (size_t)y * width + x, rr, gg, bb, 255);
            }
        } else {
            free(planes_buf);
            olvi_image_free(img);
            olvi_error_set(err, OLVI_ERR_UNSUPPORTED, "unsupported PCX bit depth/plane combination");
            return OLVI_ERR_UNSUPPORTED;
        }
    }

    free(planes_buf);
    (void)pcx_read_rle;
    olvi_error_clear(err);
    return OLVI_OK;
}

const OlviFormat olvi_format_pcx = {
    "pcx",
    "ZSoft PCX",
    "pcx",
    pcx_probe,
    pcx_decode
};
